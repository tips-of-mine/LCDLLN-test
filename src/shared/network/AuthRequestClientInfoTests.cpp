/**
 * LAUNCHER.19 — Tests du bloc « identité du build » de l'AUTH_REQUEST.
 * Encodage pur : aucune base, aucun réseau. Code de sortie 0 = succès.
 *
 * Couvre :
 *  - aller-retour complet (build, protocole, canal) ;
 *  - compatibilité descendante : payload d'un ancien client (sans bloc) accepté,
 *    has_client_info = false ;
 *  - bloc tronqué (moins de 7 octets) ignoré sans rejeter le payload ;
 *  - lecture de version.txt et du canal passé par le launcher.
 */

#include "src/shared/network/AuthRegisterPayloads.h"
#include "src/shared/network/ByteWriter.h"
#include "src/shared/network/ClientBuildInfo.h"
#include "src/shared/network/ProtocolV1Constants.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{
	int s_failCount = 0;

	/// Enregistre un échec sans interrompre la suite.
	void Assert(bool cond, const char* msg)
	{
		if (!cond)
		{
			++s_failCount;
			std::cerr << "[FAIL] " << msg << std::endl;
		}
	}

	/// Construit un payload « ancien client » : login + hash seulement.
	std::vector<uint8_t> LegacyPayload(std::string_view login, std::string_view hash)
	{
		std::vector<uint8_t> buf(engine::network::kProtocolV1MaxPacketSize, 0u);
		engine::network::ByteWriter w(buf.data(), buf.size());
		w.WriteString(login);
		w.WriteString(hash);
		buf.resize(w.Offset());
		return buf;
	}
}

using namespace engine::network;

static void TestRoundTrip()
{
	auto buf = BuildAuthRequestPayloadWithBuild("hubert", "$argon2id$x", 42u, 21u, static_cast<uint8_t>(ClientChannel::Test));
	Assert(!buf.empty(), "build non vide");
	auto p = ParseAuthRequestPayload(buf.data(), buf.size());
	Assert(p.has_value(), "parse OK");
	if (!p)
		return;
	Assert(p->login == "hubert", "login");
	Assert(p->client_hash == "$argon2id$x", "hash");
	Assert(p->has_client_info, "bloc présent");
	Assert(p->client_build == 42u, "build");
	Assert(p->protocol_version == 21u, "protocole");
	Assert(p->channel == static_cast<uint8_t>(ClientChannel::Test), "canal");
}

static void TestLegacyClientAccepted()
{
	auto buf = LegacyPayload("ancien", "hash");
	auto p = ParseAuthRequestPayload(buf.data(), buf.size());
	Assert(p.has_value(), "ancien client accepté");
	if (p)
	{
		Assert(!p->has_client_info, "ancien client : pas de bloc");
		Assert(p->client_build == 0u && p->protocol_version == 0u && p->channel == 0u, "ancien client : champs à zéro");
	}
}

static void TestTruncatedBlockIgnored()
{
	auto buf = LegacyPayload("tronque", "hash");
	buf.push_back(1);
	buf.push_back(2);
	buf.push_back(3); // 3 octets < 7 : bloc ignoré
	auto p = ParseAuthRequestPayload(buf.data(), buf.size());
	Assert(p.has_value(), "bloc tronqué : payload accepté");
	if (p)
		Assert(!p->has_client_info, "bloc tronqué : ignoré");
}

static void TestDefaultBuildUsesProcessInfo()
{
	MutableClientBuildInfo().build = 7u;
	MutableClientBuildInfo().channel = ClientChannel::Live;
	auto buf = BuildAuthRequestPayload("joueur", "hash");
	auto p = ParseAuthRequestPayload(buf.data(), buf.size());
	Assert(p.has_value() && p->has_client_info, "payload par défaut : bloc présent");
	if (p)
	{
		Assert(p->client_build == 7u, "payload par défaut : build du processus");
		Assert(p->channel == static_cast<uint8_t>(ClientChannel::Live), "payload par défaut : canal du processus");
		Assert(p->protocol_version != 0u, "payload par défaut : protocole renseigné");
	}
	MutableClientBuildInfo() = ClientBuildInfo{};
}

static void TestVersionFileAndChannelArg()
{
	const std::string dir = "auth_client_info_test_";
	{
		std::ofstream out(dir + "version.txt", std::ios::binary);
		out << "version=2026.11.0.3\r\nbuild=123\ncommit=abc\n";
	}
	char arg0[] = "lcdlln";
	char arg1[] = "--launcher-channel=test";
	char* argv[] = { arg0, arg1 };
	InitClientBuildInfo(2, argv, dir);
	const ClientBuildInfo& info = GetClientBuildInfo();
	Assert(info.version == "2026.11.0.3", "version.txt : version");
	Assert(info.build == 123u, "version.txt : build");
	Assert(info.channel == ClientChannel::Test, "argument : canal test");
	Assert(ParseClientChannel("live") == ClientChannel::Live, "canal live");
	Assert(ParseClientChannel("autre") == ClientChannel::Unknown, "canal inconnu");
	std::remove((dir + "version.txt").c_str());
	MutableClientBuildInfo() = ClientBuildInfo{};
}

int main()
{
	TestRoundTrip();
	TestLegacyClientAccepted();
	TestTruncatedBlockIgnored();
	TestDefaultBuildUsesProcessInfo();
	TestVersionFileAndChannelArg();
	if (s_failCount != 0)
	{
		std::cerr << s_failCount << " échec(s)" << std::endl;
		return 1;
	}
	std::cout << "auth_request_client_info_tests OK" << std::endl;
	return 0;
}
