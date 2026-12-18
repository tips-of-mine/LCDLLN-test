#pragma once

#include <cstdio>
#include <string>

namespace engine::client
{
	/// Réel formaté avec \p decimals décimales et virgule décimale (affichage français).
	/// Playtest du 18/12/2026 (TXT-06) : « 12.5 s » → « 12,5 s ». Affichage seul.
	inline std::string FormatDecimalFr(double value, int decimals)
	{
		char buf[64];
		const int d = decimals < 0 ? 0 : (decimals > 6 ? 6 : decimals);
		std::snprintf(buf, sizeof(buf), "%.*f", d, value);
		std::string out(buf);
		for (char& c : out)
			if (c == '.')
				c = ',';
		return out;
	}
}
