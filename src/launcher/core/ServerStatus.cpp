// ServerStatus — analyse de la réponse /api/server-status (voir ServerStatus.h).

#include "src/launcher/core/ServerStatus.h"

#include <map>

namespace lcdlln::launcher
{
	namespace
	{
		/// Analyseur JSON minimal : aplatit les valeurs scalaires d'un document en
		/// chemins « a.b » → texte (chaînes décodées, true/false/null/nombres bruts).
		/// Profondeur et taille bornées : une réponse hostile ne peut pas l'emballer.
		class FlatJson
		{
		public:
			explicit FlatJson(std::string_view s) : m_s(s) {}

			bool Parse()
			{
				SkipWs();
				if (!ParseValue("", 0))
					return false;
				SkipWs();
				return m_i == m_s.size();
			}

			const std::map<std::string, std::string>& Values() const { return m_values; }

		private:
			static constexpr int kMaxDepth = 8;
			static constexpr size_t kMaxValues = 64;

			void SkipWs()
			{
				while (m_i < m_s.size() && (m_s[m_i] == ' ' || m_s[m_i] == '\t' || m_s[m_i] == '\n' || m_s[m_i] == '\r'))
					++m_i;
			}

			static void AppendUtf8(std::string& out, uint32_t cp)
			{
				if (cp < 0x80)
					out += static_cast<char>(cp);
				else if (cp < 0x800)
				{
					out += static_cast<char>(0xC0 | (cp >> 6));
					out += static_cast<char>(0x80 | (cp & 0x3F));
				}
				else if (cp < 0x10000)
				{
					out += static_cast<char>(0xE0 | (cp >> 12));
					out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
					out += static_cast<char>(0x80 | (cp & 0x3F));
				}
				else
				{
					out += static_cast<char>(0xF0 | (cp >> 18));
					out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
					out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
					out += static_cast<char>(0x80 | (cp & 0x3F));
				}
			}

			bool ReadHex4(uint32_t& v)
			{
				if (m_i + 4 > m_s.size())
					return false;
				v = 0;
				for (int k = 0; k < 4; ++k)
				{
					const char c = m_s[m_i++];
					v <<= 4;
					if (c >= '0' && c <= '9') v |= static_cast<uint32_t>(c - '0');
					else if (c >= 'a' && c <= 'f') v |= static_cast<uint32_t>(c - 'a' + 10);
					else if (c >= 'A' && c <= 'F') v |= static_cast<uint32_t>(c - 'A' + 10);
					else return false;
				}
				return true;
			}

			/// Chaîne JSON (m_i sur le guillemet ouvrant) ; caractères de contrôle remplacés par une espace.
			bool ReadString(std::string& out)
			{
				if (m_i >= m_s.size() || m_s[m_i] != '"')
					return false;
				++m_i;
				while (m_i < m_s.size())
				{
					const char c = m_s[m_i++];
					if (c == '"')
						return true;
					if (static_cast<unsigned char>(c) < 0x20)
						return false; // contrôle brut interdit par JSON
					if (c != '\\')
					{
						out += c;
						continue;
					}
					if (m_i >= m_s.size())
						return false;
					const char e = m_s[m_i++];
					switch (e)
					{
					case '"': out += '"'; break;
					case '\\': out += '\\'; break;
					case '/': out += '/'; break;
					case 'b': case 'f': case 'n': case 'r': case 't': out += ' '; break;
					case 'u':
					{
						uint32_t cp = 0;
						if (!ReadHex4(cp))
							return false;
						if (cp >= 0xD800 && cp <= 0xDBFF)
						{
							uint32_t lo = 0;
							if (m_i + 2 > m_s.size() || m_s[m_i] != '\\' || m_s[m_i + 1] != 'u')
								return false;
							m_i += 2;
							if (!ReadHex4(lo) || lo < 0xDC00 || lo > 0xDFFF)
								return false;
							cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
						}
						else if (cp >= 0xDC00 && cp <= 0xDFFF)
							return false;
						AppendUtf8(out, cp < 0x20 ? 0x20 : cp);
						break;
					}
					default: return false;
					}
				}
				return false;
			}

			void Store(const std::string& path, std::string value)
			{
				if (m_values.size() < kMaxValues)
					m_values[path] = std::move(value);
			}

			bool ParseValue(const std::string& path, int depth)
			{
				if (depth > kMaxDepth || m_i >= m_s.size())
					return false;
				const char c = m_s[m_i];
				if (c == '{' || c == '[')
				{
					const bool object = c == '{';
					const char close = object ? '}' : ']';
					++m_i;
					SkipWs();
					if (m_i < m_s.size() && m_s[m_i] == close)
					{
						++m_i;
						return true;
					}
					for (size_t index = 0;; ++index)
					{
						std::string child;
						if (object)
						{
							std::string key;
							if (!ReadString(key))
								return false;
							SkipWs();
							if (m_i >= m_s.size() || m_s[m_i] != ':')
								return false;
							++m_i;
							SkipWs();
							child = path.empty() ? key : path + "." + key;
						}
						else
							child = path + "[" + std::to_string(index) + "]";
						if (!ParseValue(child, depth + 1))
							return false;
						SkipWs();
						if (m_i >= m_s.size())
							return false;
						if (m_s[m_i] == ',')
						{
							++m_i;
							SkipWs();
							continue;
						}
						if (m_s[m_i] == close)
						{
							++m_i;
							return true;
						}
						return false;
					}
				}
				if (c == '"')
				{
					std::string v;
					if (!ReadString(v))
						return false;
					Store(path, std::move(v));
					return true;
				}
				// Littéral : true / false / null / nombre (gardé tel quel).
				const size_t start = m_i;
				while (m_i < m_s.size() && m_s[m_i] != ',' && m_s[m_i] != '}' && m_s[m_i] != ']' && m_s[m_i] != ' '
					&& m_s[m_i] != '\n' && m_s[m_i] != '\r' && m_s[m_i] != '\t')
					++m_i;
				const std::string_view lit = m_s.substr(start, m_i - start);
				if (lit.empty())
					return false;
				const bool word = lit == "true" || lit == "false" || lit == "null";
				if (!word)
				{
					for (char d : lit)
						if (!((d >= '0' && d <= '9') || d == '-' || d == '+' || d == '.' || d == 'e' || d == 'E'))
							return false;
				}
				Store(path, std::string(lit));
				return true;
			}

			std::string_view m_s;
			size_t m_i = 0;
			std::map<std::string, std::string> m_values;
		};

		/// Nombre de jours depuis 1970-01-01 (algorithme « days from civil »).
		int64_t DaysFromCivil(int64_t y, unsigned m, unsigned d)
		{
			y -= m <= 2;
			const int64_t era = (y >= 0 ? y : y - 399) / 400;
			const unsigned yoe = static_cast<unsigned>(y - era * 400);
			const unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
			const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
			return era * 146097 + static_cast<int64_t>(doe) - 719468;
		}

		bool Digits(std::string_view s, size_t pos, size_t n, int& out)
		{
			if (pos + n > s.size())
				return false;
			out = 0;
			for (size_t k = 0; k < n; ++k)
			{
				const char c = s[pos + k];
				if (c < '0' || c > '9')
					return false;
				out = out * 10 + (c - '0');
			}
			return true;
		}
	}

	std::optional<int64_t> ParseIsoUtc(std::string_view iso)
	{
		int y, mo, d, h, mi, s;
		if (iso.size() < 20 || !Digits(iso, 0, 4, y) || iso[4] != '-' || !Digits(iso, 5, 2, mo) || iso[7] != '-'
			|| !Digits(iso, 8, 2, d) || iso[10] != 'T' || !Digits(iso, 11, 2, h) || iso[13] != ':' || !Digits(iso, 14, 2, mi)
			|| iso[16] != ':' || !Digits(iso, 17, 2, s))
			return std::nullopt;
		size_t i = 19;
		if (iso[i] == '.')
		{
			++i;
			while (i < iso.size() && iso[i] >= '0' && iso[i] <= '9')
				++i;
		}
		if (i + 1 != iso.size() || iso[i] != 'Z')
			return std::nullopt;
		if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 60)
			return std::nullopt;
		return DaysFromCivil(y, static_cast<unsigned>(mo), static_cast<unsigned>(d)) * 86400 + h * 3600 + mi * 60 + s;
	}

	std::optional<ServerStatusInfo> ParseServerStatus(std::string_view json)
	{
		if (json.size() > 64 * 1024)
			return std::nullopt;
		FlatJson parser(json);
		if (!parser.Parse())
			return std::nullopt;
		const auto& v = parser.Values();
		ServerStatusInfo info;
		if (auto it = v.find("status"); it != v.end())
		{
			if (it->second == "online") info.state = PortalServerState::Online;
			else if (it->second == "offline") info.state = PortalServerState::Offline;
			else if (it->second == "maintenance") info.state = PortalServerState::Maintenance;
		}
		const auto start = v.find("window.start");
		const auto end = v.find("window.end");
		if (start != v.end() && end != v.end())
		{
			const auto s = ParseIsoUtc(start->second);
			const auto e = ParseIsoUtc(end->second);
			if (s && e && *e > *s)
			{
				MaintenanceWindow w;
				w.start = *s;
				w.end = *e;
				const auto active = v.find("window.active");
				w.active = active != v.end() && active->second == "true";
				if (const auto msg = v.find("window.message"); msg != v.end())
					w.message = msg->second.substr(0, 1200);
				info.window = std::move(w);
			}
		}
		return info;
	}
}
