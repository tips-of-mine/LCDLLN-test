#include "src/masterd/handlers/auth/AuthRegisterHandler.h"
#include "src/shared/network/NetServer.h"
#include "src/masterd/account/AccountStore.h"
#include "src/masterd/session/SessionManager.h"
#include "src/shared/security/RateLimitAndBan.h"
#include "src/shared/security/SecurityAuditLog.h"
#include "src/masterd/session/ConnectionSessionMap.h"
#include "src/shared/account/AccountValidation.h"
#include "src/masterd/handlers/password/PasswordResetStore.h"
#include "src/masterd/email/SmtpMailer.h"
#include "src/shared/security/CaptchaVerifier.h"    // M33.3
#include "src/masterd/email/LocalizedEmail.h"
#include "src/shared/network/AuthRegisterPayloads.h"
#include "src/shared/network/ClientBuildInfo.h"
#include "src/shared/network/ServerProtocol.h"
#include "src/shared/network/ErrorPacket.h"
#include "src/shared/network/NetErrorCode.h"
#include "src/shared/network/ProtocolV1Constants.h"
#include "src/shared/auth/Argon2Hash.h"
#include "src/shared/anniversary/AnniversaryMath.h" // validation birth_date (spec 2026-07-18)
#include "src/shared/core/Log.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

namespace engine::server
{
	namespace
	{
		std::string ConnIdToRateLimitKey(uint32_t connId)
		{
			return "conn:" + std::to_string(connId);
		}

		uint64_t ServerTimeSecondsSinceEpoch()
		{
			return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(
				std::chrono::system_clock::now().time_since_epoch()).count());
		}
	}

	void AuthRegisterHandler::SetServer(NetServer* server) { m_server = server; }
	void AuthRegisterHandler::SetAccountStore(AccountStore* store) { m_accountStore = store; }
	void AuthRegisterHandler::SetSessionManager(SessionManager* sessionManager) { m_sessionManager = sessionManager; }
	void AuthRegisterHandler::SetRateLimitAndBan(RateLimitAndBan* rateLimit) { m_rateLimit = rateLimit; }
	void AuthRegisterHandler::SetSecurityAuditLog(SecurityAuditLog* auditLog) { m_auditLog = auditLog; }
	void AuthRegisterHandler::SetConnectionSessionMap(ConnectionSessionMap* map) { m_connectionSessionMap = map; }
	void AuthRegisterHandler::SetPasswordResetStore(PasswordResetStore* rs) { m_resetStore = rs; }
	void AuthRegisterHandler::SetSmtpConfig(const SmtpConfig* cfg) { m_smtpConfig = cfg; }
	void AuthRegisterHandler::SetCaptchaVerifier(CaptchaVerifier* cv) { m_captchaVerifier = cv; } // M33.3

	void AuthRegisterHandler::HandlePacket(uint32_t connId, uint16_t opcode, uint32_t requestId, uint64_t sessionIdHeader,
		const uint8_t* payload, size_t payloadSize)
	{
		if (!m_server)
		{
			LOG_WARN(Auth, "[AuthRegisterHandler] HandlePacket: no server set");
			return;
		}
		if (opcode == engine::network::kOpcodeHeartbeat)
		{
			if (sessionIdHeader != 0 && m_sessionManager)
				m_sessionManager->Touch(sessionIdHeader);
			return;
		}
		if (opcode == engine::network::kOpcodeRegisterRequest)
		{
			HandleRegister(connId, requestId, sessionIdHeader, payload, payloadSize);
			return;
		}
		if (opcode == engine::network::kOpcodeAuthRequest)
		{
			HandleAuth(connId, requestId, sessionIdHeader, payload, payloadSize);
			return;
		}
		if (opcode == engine::network::kOpcodeUsernameAvailableRequest)
		{
			HandleUsernameAvailable(connId, requestId, sessionIdHeader, payload, payloadSize);
			return;
		}
	}

	void AuthRegisterHandler::HandleRegister(uint32_t connId, uint32_t requestId, uint64_t sessionIdHeader,
		const uint8_t* payload, size_t payloadSize)
	{
		using namespace engine::network;
		LOG_DEBUG(Auth, "[AUTH] HandleRegister connId={}", connId);
		const std::string ipKey = ConnIdToRateLimitKey(connId);
		if (m_rateLimit && !m_rateLimit->TryConsumeRegister(ipKey))
		{
			// Peut arriver en rafale si le client renvoie l’inscription en boucle ; éviter un WARN par paquet.
			LOG_DEBUG(Auth, "[AuthRegisterHandler] Register rate limited (connId={})", connId);
			auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "rate limited", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}
		auto parsed = ParseRegisterRequestPayload(payload, payloadSize);
		if (!parsed)
		{
			LOG_WARN(Auth, "[AuthRegisterHandler] Register: invalid payload");
			auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "invalid payload", requestId, sessionIdHeader);
			if (!pkt.empty())
				m_server->Send(connId, pkt);
			return;
		}

		// M33.3: CAPTCHA verification on registration.
		if (m_captchaVerifier && m_captchaVerifier->IsEnabled())
		{
			const bool captchaOk = m_captchaVerifier->Verify(parsed->captcha_token, "");
			if (!captchaOk)
			{
				LOG_WARN(Auth, "[AuthRegisterHandler] Register: CAPTCHA verification failed (connId={})", connId);
				if (m_auditLog) m_auditLog->LogRegisterFail(ipKey, "captcha_failed");
				auto pkt = BuildErrorPacket(NetErrorCode::BAD_REQUEST, "captcha failed", requestId, sessionIdHeader);
				if (!pkt.empty())
					m_server->Send(connId, pkt);
				return;
			}
			LOG_DEBUG(Auth, "[AuthRegisterHandler] Register: CAPTCHA OK (connId={})", connId);
		}
		std::string login_norm(NormaliseLoginView(parsed->login));
		if (login_norm.empty())
		{
			LOG_WARN(Auth, "[AUTH] HandleRegister result={}", "FAIL");
			if (m_auditLog) m_auditLog->LogRegisterFail(ipKey, "invalid_login");
			auto pkt = BuildRegisterResponseErrorPacket(NetErrorCode::INVALID_LOGIN, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		auto loginErr = ValidateLogin(login_norm);
		if (loginErr != NetErrorCode::OK)
		{
			LOG_WARN(Auth, "[AUTH] HandleRegister result={}", "FAIL");
			if (m_auditLog) m_auditLog->LogRegisterFail(ipKey, "invalid_login");
			auto pkt = BuildRegisterResponseErrorPacket(loginErr, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		LOG_INFO(Auth, "[AuthRegisterHandler] Register attempt (connId={}, login={})", connId, login_norm);
		std::string email_norm = NormaliseEmail(parsed->email);
		if (!email_norm.empty())
		{
			auto emailErr = ValidateEmail(email_norm);
			if (emailErr != NetErrorCode::OK)
			{
				LOG_WARN(Auth, "[AUTH] HandleRegister result={}", "FAIL");
				if (m_auditLog) m_auditLog->LogRegisterFail(ipKey, "invalid_email");
				auto pkt = BuildRegisterResponseErrorPacket(emailErr, requestId, sessionIdHeader);
				if (!pkt.empty()) m_server->Send(connId, pkt);
				return;
			}
		}
		if (!m_accountStore)
		{
			LOG_ERROR(Auth, "[AuthRegisterHandler] Register: no account store");
			auto pkt = BuildErrorPacket(NetErrorCode::INTERNAL_ERROR, "unavailable", requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		if (m_accountStore->ExistsLogin(login_norm))
		{
			LOG_WARN(Auth, "[AUTH] HandleRegister result={}", "FAIL");
			if (m_auditLog) m_auditLog->LogRegisterFail(ipKey, "login_taken");
			auto pkt = BuildRegisterResponseErrorPacket(NetErrorCode::LOGIN_ALREADY_TAKEN, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		if (!email_norm.empty() && m_accountStore->ExistsEmail(email_norm))
		{
			LOG_WARN(Auth, "[AUTH] HandleRegister result={}", "FAIL");
			if (m_auditLog) m_auditLog->LogRegisterFail(ipKey, "email_taken");
			auto pkt = BuildRegisterResponseErrorPacket(NetErrorCode::INVALID_EMAIL, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		// Anniversaires (spec 2026-07-18) — birth_date devient une donnée de
		// GAMEPLAY immuable (récompenses du jour J) : validation STRICTE côté
		// serveur à l'inscription (seul moment où elle peut être écrite).
		// Format yyyy-mm-dd, date calendaire réelle, >= 1900, pas dans le
		// futur. Le client valide déjà le format ; un payload forgé est
		// rejeté ici.
		if (!parsed->birth_date.empty()
			&& !engine::anniversary::IsValidBirthDate(parsed->birth_date, engine::anniversary::TodayUtc()))
		{
			LOG_WARN(Auth, "[AUTH] HandleRegister result={}", "FAIL");
			if (m_auditLog) m_auditLog->LogRegisterFail(ipKey, "invalid_birth_date");
			auto pkt = BuildRegisterResponseErrorPacket(NetErrorCode::REGISTRATION_INVALID, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		const AccountEmailLocale emailLocale = ParseAccountEmailLocale(parsed->locale_tag);
		std::string tag_id;
		uint64_t account_id = m_accountStore->CreateAccount(
			login_norm,
			email_norm,
			parsed->client_hash,
			parsed->first_name,
			parsed->last_name,
			parsed->birth_date,
			parsed->country_code,
			tag_id,
			emailLocale);
		if (account_id == 0)
		{
			LOG_WARN(Auth, "[AUTH] HandleRegister result={}", "FAIL");
			if (m_auditLog) m_auditLog->LogRegisterFail(ipKey, "create_failed");
			auto pkt = BuildRegisterResponseErrorPacket(NetErrorCode::REGISTRATION_INVALID, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		if (m_auditLog) m_auditLog->LogRegisterSuccess(ipKey, account_id);
		uint8_t one = 1;
		auto pkt = BuildRegisterResponsePacket(one, account_id, tag_id, requestId, sessionIdHeader);
		if (!pkt.empty())
			m_server->Send(connId, pkt);
		LOG_INFO(Auth, "[AuthRegisterHandler] Register success (connId={}, account_id={})", connId, account_id);

		// M33.2: If email is provided, generate a verification code and send it.
		if (!email_norm.empty() && m_resetStore && m_smtpConfig && !m_smtpConfig->host.empty())
		{
			if (m_resetStore->CanSendEmail(account_id))
			{
				std::string code = m_resetStore->CreateVerificationCode(account_id);
				if (!code.empty())
				{
					std::string subject;
					std::string body;
					bool isHtml = false;
					BuildVerificationEmail(emailLocale, code, subject, body, isHtml);
					LOG_INFO(Auth, "[AuthRegisterHandler] envoi email vérification (account_id={})", account_id);
					m_accountStore->PersistEmailVerificationCode(account_id, code);
					const bool sent = SmtpMailer::Send(*m_smtpConfig, email_norm, subject, body, isHtml);
					if (sent)
					{
						m_resetStore->RecordEmailSent(account_id);
						LOG_INFO(Auth, "[AuthRegisterHandler] email vérification envoyé (account_id={})", account_id);
					}
					else
						LOG_WARN(Auth,
							"[AuthRegisterHandler] échec envoi email vérification (account_id={}) — lignes [SMTP] / sous-système Smtp (log.level Info conseillé)",
							account_id);
				}
				else
				{
					LOG_WARN(Auth, "[AuthRegisterHandler] CreateVerificationCode failed (account_id={})", account_id);
				}
			}
			else
			{
				LOG_WARN(Auth, "[AuthRegisterHandler] Email verification rate limit hit (account_id={})", account_id);
			}
		}
		else if (!email_norm.empty() && m_resetStore)
		{
			// SMTP absent ou smtp.host vide : pas d'envoi ; code généré et persisté quand même (saisie manuelle en dev).
			std::string code = m_resetStore->CreateVerificationCode(account_id);
			if (!code.empty())
			{
				m_accountStore->PersistEmailVerificationCode(account_id, code);
				LOG_WARN(Auth,
					"[AuthRegisterHandler] Pas d'envoi d'e-mail de vérification : SMTP désactivé ou mal configuré "
					"(fichier référencé par smtp.config_file dans config.json — défaut smtp.local.json au même dossier que config.json — "
					"avec smtp.host et smtp.port valides). Code de secours (développement) account_id={} : {}",
					account_id,
					code);
			}
		}
	}

	void AuthRegisterHandler::HandleAuth(uint32_t connId, uint32_t requestId, uint64_t sessionIdHeader,
		const uint8_t* payload, size_t payloadSize)
	{
		using namespace engine::network;
		LOG_DEBUG(Auth, "[AUTH] HandleAuth connId={}", connId);
		const std::string ipKey = ConnIdToRateLimitKey(connId);
		if (m_rateLimit && m_rateLimit->IsBanned(ipKey))
		{
			m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
			LOG_WARN(Auth, "[AUTH] HandleAuth result={} session_id={}", "FAIL", (unsigned long long)0);
			auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::BAD_REQUEST, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		if (m_rateLimit && !m_rateLimit->TryConsumeAuth(ipKey))
		{
			m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
			LOG_WARN(Auth, "[AuthRegisterHandler] Auth rate limited (connId={})", connId);
			auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::BAD_REQUEST, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		auto parsed = ParseAuthRequestPayload(payload, payloadSize);
		if (!parsed)
		{
			m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
			LOG_WARN(Auth, "[AuthRegisterHandler] Auth: invalid payload");
			if (m_auditLog) m_auditLog->LogLoginFail(ipKey, "invalid_payload");
			if (m_rateLimit) m_rateLimit->RecordAuthFailure(ipKey);
			auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::BAD_REQUEST, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		std::string login_norm(NormaliseLoginView(parsed->login));
		LOG_INFO(Auth, "[AuthRegisterHandler] Auth attempt (connId={}, login={})", connId, login_norm);
		if (login_norm.empty())
		{
			m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
			LOG_WARN(Auth, "[AUTH] HandleAuth result={} session_id={}", "FAIL", (unsigned long long)0);
			if (m_auditLog) m_auditLog->LogLoginFail(ipKey, "invalid_login");
			if (m_rateLimit) m_rateLimit->RecordAuthFailure(ipKey);
			auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::INVALID_CREDENTIALS, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		if (!m_accountStore || !m_sessionManager)
		{
			m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
			LOG_ERROR(Auth, "[AuthRegisterHandler] Auth: no store or session manager");
			auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::INTERNAL_ERROR, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		auto opt = m_accountStore->FindByLogin(login_norm);
		if (!opt)
		{
			m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
			LOG_WARN(Auth, "[AUTH] HandleAuth result={} session_id={}", "FAIL", (unsigned long long)0);
			if (m_auditLog) m_auditLog->LogLoginFail(ipKey, "account_not_found");
			if (m_rateLimit) m_rateLimit->RecordAuthFailure(ipKey);
			auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::ACCOUNT_NOT_FOUND, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		if (opt->status != AccountStatus::Active)
		{
			m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
			LOG_WARN(Auth, "[AUTH] HandleAuth result={} session_id={}", "FAIL", (unsigned long long)0);
			if (m_auditLog) m_auditLog->LogLoginFail(ipKey, "account_locked");
			auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::ACCOUNT_LOCKED, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		bool hashOk = engine::auth::Verify(parsed->client_hash, opt->final_hash);
		LOG_INFO(Auth, "[AUTH] HandleAuth login={} hash_ok={}", login_norm, (int)hashOk);
		if (!hashOk)
		{
			m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
			LOG_WARN(Auth, "[AuthRegisterHandler] Auth: invalid password hash for login={} (wrong password, ou compte créé hors client jeu / format password_hash incompatible)", login_norm);
			if (m_auditLog) m_auditLog->LogLoginFail(ipKey, "invalid_credentials");
			if (m_rateLimit) m_rateLimit->RecordAuthFailure(ipKey);
			auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::INVALID_CREDENTIALS, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			LOG_DEBUG(Auth, "[AUTH] HandleAuth result={} session_id={}", "FAIL", (unsigned long long)0);
			return;
		}
		// LAUNCHER.19 — identité du build client (bloc optionnel de l'AUTH_REQUEST).
		// Vérifiée APRÈS le mot de passe : un tiers ne peut pas sonder la version du serveur
		// ni l'existence d'un compte de test sans identifiants valides.
		if (parsed->has_client_info)
		{
			LOG_INFO(Auth, "[AUTH] client build={} protocol={} channel={} (serveur protocol={})",
				parsed->client_build, parsed->protocol_version, static_cast<unsigned>(parsed->channel),
				engine::server::kProtocolVersion);
			// Protocole gameplay différent : le client ne pourrait pas jouer (paquets UDP
			// rejetés sans message). On refuse ici avec un code explicite : le client
			// invite le joueur à relancer le launcher (docs/LAUNCHER.md).
			if (parsed->protocol_version != engine::server::kProtocolVersion)
			{
				m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
				LOG_WARN(Auth, "[AUTH] HandleAuth result=FAIL reason=client_outdated login={} client_protocol={} server_protocol={}",
					login_norm, parsed->protocol_version, engine::server::kProtocolVersion);
				if (m_auditLog) m_auditLog->LogLoginFail(ipKey, "client_outdated");
				auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::CLIENT_OUTDATED, requestId, sessionIdHeader);
				if (!pkt.empty()) m_server->Send(connId, pkt);
				return;
			}
			// Canal test réservé aux comptes GameMaster et au-dessus (décision du propriétaire,
			// docs/LAUNCHER.md). Le canal est déclaré par le client : c'est une barrière
			// d'usage, pas une protection anti-triche (un binaire test reste téléchargeable).
			if (parsed->channel == static_cast<uint8_t>(ClientChannel::Test)
				&& m_accountStore->GetRole(opt->account_id) < AccountRole::GameMaster)
			{
				m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
				LOG_WARN(Auth, "[AUTH] HandleAuth result=FAIL reason=channel_restricted login={}", login_norm);
				if (m_auditLog) m_auditLog->LogLoginFail(ipKey, "channel_restricted");
				auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::CHANNEL_RESTRICTED, requestId, sessionIdHeader);
				if (!pkt.empty()) m_server->Send(connId, pkt);
				return;
			}
		}
		uint64_t session_id = m_sessionManager->CreateSession(opt->account_id);
		if (session_id == 0)
		{
			m_authFailTotal.fetch_add(1, std::memory_order_relaxed);
			LOG_WARN(Auth, "[AUTH] HandleAuth result={} session_id={}", "FAIL", (unsigned long long)0);
			if (m_auditLog) m_auditLog->LogLoginFail(ipKey, "already_logged_in");
			auto pkt = BuildAuthResponseErrorPacket(NetErrorCode::ALREADY_LOGGED_IN, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		m_sessionManager->SetState(session_id, SessionState::Authenticated);
		if (m_auditLog) m_auditLog->LogLoginSuccess(ipKey, opt->account_id, session_id);
		if (m_auditLog) m_auditLog->LogSessionCreated(session_id, opt->account_id);
		uint64_t server_time = ServerTimeSecondsSinceEpoch();
		// LAUNCHER.19 — version_gate = version du protocole gameplay attendue par ce serveur
		// (le client compare sa propre kProtocolVersion ; 0 n'est plus jamais envoyé).
		const uint32_t version_gate = engine::server::kProtocolVersion;
		uint8_t one = 1;
		auto pkt = BuildAuthResponsePacket(one, session_id, server_time, version_gate, requestId, sessionIdHeader);
		if (!pkt.empty())
			m_server->Send(connId, pkt);
		if (m_connectionSessionMap)
			m_connectionSessionMap->Add(connId, session_id);
		m_authSuccessTotal.fetch_add(1, std::memory_order_relaxed);
		LOG_INFO(Auth, "[AuthRegisterHandler] Auth success (connId={}, account_id={}, session_id={})", connId, opt->account_id, session_id);
	}

	void AuthRegisterHandler::HandleUsernameAvailable(uint32_t connId, uint32_t requestId, uint64_t sessionIdHeader,
		const uint8_t* payload, size_t payloadSize)
	{
		using namespace engine::network;
		auto parsed = ParseUsernameAvailableRequestPayload(payload, payloadSize);
		if (!parsed)
		{
			LOG_DEBUG(Auth, "[AuthRegisterHandler] UsernameAvailable: invalid payload (connId={})", connId);
			return;
		}
		if (!m_accountStore)
		{
			LOG_WARN(Auth, "[AuthRegisterHandler] UsernameAvailable: no account store");
			auto pkt = BuildUsernameAvailableResponsePacket(0, parsed->seq, requestId, sessionIdHeader);
			if (!pkt.empty()) m_server->Send(connId, pkt);
			return;
		}
		const bool taken = m_accountStore->ExistsLogin(parsed->login);
		const uint8_t available = taken ? 0u : 1u;
		auto pkt = BuildUsernameAvailableResponsePacket(available, parsed->seq, requestId, sessionIdHeader);
		if (!pkt.empty())
			m_server->Send(connId, pkt);
		LOG_DEBUG(Auth, "[AuthRegisterHandler] UsernameAvailable: login={} available={}", parsed->login, (int)available);
	}
}
