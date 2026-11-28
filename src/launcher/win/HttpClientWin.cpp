// Client HTTPS WinHTTP du launcher (voir HttpClientWin.h).
#include "src/launcher/win/HttpClientWin.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>

#include <memory>

namespace lcdlln::launcher::win
{
	namespace
	{
		/// UTF-8 → UTF-16.
		std::wstring Widen(const std::string& s)
		{
			if (s.empty())
				return {};
			const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
			std::wstring w(static_cast<size_t>(n), L'\0');
			MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
			return w;
		}

		/// UTF-16 → UTF-8.
		std::string Narrow(const std::wstring& w)
		{
			if (w.empty())
				return {};
			const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
			std::string s(static_cast<size_t>(n), '\0');
			WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
			return s;
		}

		/// Fermeture automatique des poignées WinHTTP.
		struct HandleCloser
		{
			void operator()(void* h) const
			{
				if (h)
					WinHttpCloseHandle(h);
			}
		};
		using Handle = std::unique_ptr<void, HandleCloser>;

		/// Message d'erreur WinHTTP lisible.
		std::string LastError(const char* what)
		{
			return std::string(what) + " (erreur " + std::to_string(GetLastError()) + ")";
		}

		/// Une requête GET (sans suivi de redirection). Renseigne \p status et, en cas de
		/// redirection, \p location.
		bool GetOnce(HINTERNET session, const std::string& url, uint64_t begin, uint64_t end, std::vector<uint8_t>& out,
			std::string& error, DWORD& status, std::string& location, const std::function<void(uint64_t)>& onBytes,
			const std::atomic<bool>& cancel, uint64_t maxBytes)
		{
			std::wstring wurl = Widen(url);
			// Longueurs à -1 : WinHttpCrackUrl renvoie des pointeurs dans wurl (aucune limite
			// de taille ; les URL signées du CDN de GitHub dépassent 1 000 caractères).
			URL_COMPONENTS parts{};
			parts.dwStructSize = sizeof(parts);
			parts.dwHostNameLength = static_cast<DWORD>(-1);
			parts.dwUrlPathLength = static_cast<DWORD>(-1);
			parts.dwExtraInfoLength = static_cast<DWORD>(-1);
			parts.dwSchemeLength = static_cast<DWORD>(-1);
			if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &parts) || parts.lpszHostName == nullptr)
			{
				error = "URL invalide : " + url;
				return false;
			}
			if (parts.nScheme != INTERNET_SCHEME_HTTPS)
			{
				error = "seules les URL https sont acceptées : " + url;
				return false;
			}
			const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
			std::wstring object = parts.lpszUrlPath ? std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) : std::wstring(L"/");
			if (parts.lpszExtraInfo)
				object += std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength);
			Handle connect(WinHttpConnect(session, host.c_str(), parts.nPort, 0));
			if (!connect)
			{
				error = LastError("connexion impossible");
				return false;
			}
			Handle request(WinHttpOpenRequest(connect.get(), L"GET", object.c_str(), nullptr, WINHTTP_NO_REFERER,
				WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
			if (!request)
			{
				error = LastError("requête impossible");
				return false;
			}
			DWORD noRedirect = WINHTTP_DISABLE_REDIRECTS;
			WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &noRedirect, sizeof(noRedirect));
			std::wstring headers;
			if (end > begin)
				headers = L"Range: bytes=" + std::to_wstring(begin) + L"-" + std::to_wstring(end - 1) + L"\r\n";
			if (!WinHttpSendRequest(request.get(), headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(),
					headers.empty() ? 0 : static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
				|| !WinHttpReceiveResponse(request.get(), nullptr))
			{
				error = LastError("échange HTTPS impossible");
				return false;
			}
			DWORD size = sizeof(status);
			WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
				&status, &size, WINHTTP_NO_HEADER_INDEX);
			if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308)
			{
				DWORD len = 0;
				WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &len,
					WINHTTP_NO_HEADER_INDEX);
				std::wstring loc(len / sizeof(wchar_t), L'\0');
				if (len > 0
					&& WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, loc.data(), &len,
						WINHTTP_NO_HEADER_INDEX))
				{
					loc.resize(len / sizeof(wchar_t));
					location = Narrow(loc);
					return true;
				}
				error = "redirection sans destination";
				return false;
			}
			const bool ranged = end > begin;
			if ((ranged && status != 206) || (!ranged && status != 200))
			{
				error = "réponse HTTP " + std::to_string(status) + " pour " + url
					+ (ranged && status == 200 ? " (le serveur ignore les requêtes partielles)" : "");
				return false;
			}
			const uint64_t expected = ranged ? end - begin : 0;
			out.clear();
			if (ranged)
				out.reserve(static_cast<size_t>(expected));
			std::vector<uint8_t> chunk(256u * 1024u);
			while (true)
			{
				if (cancel)
				{
					error = "annulé";
					return false;
				}
				DWORD read = 0;
				if (!WinHttpReadData(request.get(), chunk.data(), static_cast<DWORD>(chunk.size()), &read))
				{
					error = LastError("réception interrompue");
					return false;
				}
				if (read == 0)
					break;
				if (out.size() + read > (ranged ? expected : maxBytes))
				{
					error = "réponse plus grande que prévu : " + url;
					return false;
				}
				out.insert(out.end(), chunk.data(), chunk.data() + read);
				if (onBytes)
					onBytes(read);
			}
			if (ranged && out.size() != expected)
			{
				error = "réponse incomplète : " + url;
				return false;
			}
			return true;
		}
	}

	bool HttpGet(const std::string& url, uint64_t begin, uint64_t end, std::vector<uint8_t>& out, std::string& error,
		const std::function<void(uint64_t)>& onBytes, const std::atomic<bool>& cancel, uint64_t maxBytes)
	{
		Handle session(WinHttpOpen(L"LCDLLN-Launcher/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
			WINHTTP_NO_PROXY_BYPASS, 0));
		if (!session)
			session.reset(WinHttpOpen(L"LCDLLN-Launcher/1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
				WINHTTP_NO_PROXY_BYPASS, 0));
		if (!session)
		{
			error = LastError("WinHTTP indisponible");
			return false;
		}
		WinHttpSetTimeouts(session.get(), 15000, 15000, 30000, 60000);
		std::string current = url;
		for (int hop = 0; hop < 6; ++hop)
		{
			DWORD status = 0;
			std::string location;
			if (!GetOnce(session.get(), current, begin, end, out, error, status, location, onBytes, cancel, maxBytes))
				return false;
			if (location.empty())
				return true;
			current = location;
		}
		error = "trop de redirections : " + url;
		return false;
	}
}
