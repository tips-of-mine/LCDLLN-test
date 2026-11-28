// Implémentation des codecs du stockage de mise à jour (voir Codec.h et docs/LAUNCHER.md).
#include "src/launcher/core/Codec.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <queue>
#include <utility>

namespace lcdlln::launcher
{
	namespace
	{
		// ---------------------------------------------------------------------
		// Entiers variables (LEB128 non signé)
		// ---------------------------------------------------------------------

		/// Ajoute \p v en LEB128 à \p out.
		void PutVarint(std::vector<uint8_t>& out, uint64_t v)
		{
			while (v >= 0x80u)
			{
				out.push_back(static_cast<uint8_t>(v | 0x80u));
				v >>= 7;
			}
			out.push_back(static_cast<uint8_t>(v));
		}

		/// Lit un LEB128 ; false si le tampon est épuisé ou l'entier dépasse 64 bits.
		bool GetVarint(const uint8_t* in, size_t size, size_t& pos, uint64_t& v)
		{
			v = 0;
			for (unsigned shift = 0; shift < 64; shift += 7)
			{
				if (pos >= size)
					return false;
				const uint8_t b = in[pos++];
				v |= static_cast<uint64_t>(b & 0x7Fu) << shift;
				if ((b & 0x80u) == 0)
					return true;
			}
			return false;
		}

		// ---------------------------------------------------------------------
		// LZ (dictionnaire glissant)
		// ---------------------------------------------------------------------

		constexpr size_t kLzMinMatch = 4;
		constexpr size_t kLzMaxMatch = 1u << 16;
		constexpr size_t kLzWindowBits = 18; // 256 Kio
		constexpr size_t kLzWindow = size_t(1) << kLzWindowBits;
		constexpr unsigned kLzHashBits = 17;
		constexpr int kLzChainDepth = 16;

		inline uint32_t Read32(const uint8_t* p)
		{
			uint32_t v;
			std::memcpy(&v, p, 4);
			return v;
		}

		inline uint32_t LzHash(uint32_t v)
		{
			return (v * 2654435761u) >> (32u - kLzHashBits);
		}

		/// Écrit un jeton « littéraux » (longueur + octets).
		void EmitLiterals(std::vector<uint8_t>& out, const uint8_t* data, size_t from, size_t to)
		{
			PutVarint(out, to - from);
			out.insert(out.end(), data + from, data + to);
		}

		std::vector<uint8_t> LzCompress(const uint8_t* data, size_t n)
		{
			std::vector<uint8_t> out;
			out.reserve(n / 2 + 16);
			if (n < kLzMinMatch || n > 0xFFFFFFFFu)
			{
				EmitLiterals(out, data, 0, n);
				return out;
			}
			std::vector<int64_t> head(size_t(1) << kLzHashBits, -1);
			std::vector<int64_t> prev(kLzWindow, -1);
			auto insert = [&](size_t p) {
				const uint32_t h = LzHash(Read32(data + p));
				prev[p & (kLzWindow - 1)] = head[h];
				head[h] = static_cast<int64_t>(p);
			};
			size_t pos = 0;
			size_t litStart = 0;
			while (pos + kLzMinMatch <= n)
			{
				const uint32_t h = LzHash(Read32(data + pos));
				size_t bestLen = 0;
				size_t bestOff = 0;
				int64_t cand = head[h];
				const size_t maxLen = std::min(kLzMaxMatch, n - pos);
				for (int depth = 0; cand >= 0 && depth < kLzChainDepth; ++depth)
				{
					const size_t c = static_cast<size_t>(cand);
					if (pos - c >= kLzWindow)
						break;
					if (data[c + bestLen] == data[pos + bestLen] || bestLen == 0)
					{
						size_t len = 0;
						while (len < maxLen && data[c + len] == data[pos + len])
							++len;
						if (len > bestLen)
						{
							bestLen = len;
							bestOff = pos - c;
							if (len == maxLen)
								break;
						}
					}
					const int64_t next = prev[c & (kLzWindow - 1)];
					if (next >= cand) // entrée écrasée par l'anneau : chaîne terminée
						break;
					cand = next;
				}
				insert(pos);
				if (bestLen >= kLzMinMatch)
				{
					EmitLiterals(out, data, litStart, pos);
					PutVarint(out, bestLen - kLzMinMatch);
					PutVarint(out, bestOff);
					const size_t end = pos + bestLen;
					for (size_t p = pos + 1; p < end && p + kLzMinMatch <= n; ++p)
						insert(p);
					pos = end;
					litStart = pos;
				}
				else
				{
					++pos;
				}
			}
			EmitLiterals(out, data, litStart, n); // jeton final (éventuellement vide)
			return out;
		}

		bool LzDecompress(const uint8_t* in, size_t inSize, uint8_t* out, size_t rawSize)
		{
			size_t ip = 0;
			size_t op = 0;
			while (true)
			{
				uint64_t lit = 0;
				if (!GetVarint(in, inSize, ip, lit))
					return false;
				if (lit > rawSize - op || lit > inSize - ip)
					return false;
				std::memcpy(out + op, in + ip, static_cast<size_t>(lit));
				op += static_cast<size_t>(lit);
				ip += static_cast<size_t>(lit);
				if (op == rawSize)
					return true;
				uint64_t lenMinus = 0;
				uint64_t off = 0;
				if (!GetVarint(in, inSize, ip, lenMinus) || !GetVarint(in, inSize, ip, off))
					return false;
				const uint64_t len = lenMinus + kLzMinMatch;
				if (off == 0 || off > op || len > rawSize - op)
					return false;
				// Copie octet par octet : la source peut chevaucher la destination (répétition).
				const uint8_t* src = out + op - off;
				for (uint64_t i = 0; i < len; ++i)
					out[op + i] = src[i];
				op += static_cast<size_t>(len);
			}
		}

		// ---------------------------------------------------------------------
		// Huffman d'ordre 0, par blocs
		// ---------------------------------------------------------------------

		constexpr size_t kHuffBlock = 256u * 1024u;
		constexpr unsigned kHuffMaxLen = 15;
		constexpr uint8_t kBlockRaw = 0;
		constexpr uint8_t kBlockHuffman = 1;
		constexpr uint8_t kBlockRun = 2;

		/// Longueurs de code (<= kHuffMaxLen) à partir des fréquences ; 0 = symbole absent.
		void BuildCodeLengths(const uint64_t freq[256], uint8_t lengths[256])
		{
			std::vector<uint64_t> f(freq, freq + 256);
			while (true)
			{
				// Arbre de Huffman classique : nœuds feuilles 0..255, internes ensuite.
				struct Node { uint64_t weight; int left; int right; };
				std::vector<Node> nodes;
				using Item = std::pair<uint64_t, int>;
				std::priority_queue<Item, std::vector<Item>, std::greater<Item>> heap;
				for (int s = 0; s < 256; ++s)
				{
					nodes.push_back({ f[s], -1, -1 });
					if (f[s] > 0)
						heap.push({ f[s], s });
				}
				std::memset(lengths, 0, 256);
				if (heap.size() == 1)
				{
					lengths[heap.top().second] = 1;
					return;
				}
				while (heap.size() > 1)
				{
					const Item a = heap.top(); heap.pop();
					const Item b = heap.top(); heap.pop();
					nodes.push_back({ a.first + b.first, a.second, b.second });
					heap.push({ a.first + b.first, static_cast<int>(nodes.size() - 1) });
				}
				// Profondeur de chaque feuille (parcours itératif).
				unsigned maxLen = 0;
				std::vector<std::pair<int, unsigned>> stack;
				stack.push_back({ heap.top().second, 0u });
				while (!stack.empty())
				{
					const auto [id, depth] = stack.back();
					stack.pop_back();
					if (nodes[id].left < 0)
					{
						lengths[id] = static_cast<uint8_t>(depth == 0 ? 1 : depth);
						maxLen = std::max(maxLen, depth);
						continue;
					}
					stack.push_back({ nodes[id].left, depth + 1 });
					stack.push_back({ nodes[id].right, depth + 1 });
				}
				if (maxLen <= kHuffMaxLen)
					return;
				// Trop profond : on aplatit la distribution et on recommence.
				for (auto& v : f)
					if (v > 0)
						v = (v >> 1) | 1u;
			}
		}

		/// Codes canoniques (MSB en premier) à partir des longueurs.
		void CanonicalCodes(const uint8_t lengths[256], uint16_t codes[256])
		{
			uint16_t count[kHuffMaxLen + 1] = {};
			for (int s = 0; s < 256; ++s)
				++count[lengths[s]];
			count[0] = 0;
			uint16_t next[kHuffMaxLen + 2] = {};
			uint16_t code = 0;
			for (unsigned len = 1; len <= kHuffMaxLen; ++len)
			{
				code = static_cast<uint16_t>((code + count[len - 1]) << 1);
				next[len] = code;
			}
			for (int s = 0; s < 256; ++s)
				codes[s] = lengths[s] ? next[lengths[s]]++ : 0;
		}

		/// Inverse l'ordre des \p len bits de poids faible.
		inline uint32_t ReverseBits(uint32_t v, unsigned len)
		{
			uint32_t r = 0;
			for (unsigned i = 0; i < len; ++i)
			{
				r = (r << 1) | (v & 1u);
				v >>= 1;
			}
			return r;
		}

		void HuffmanCompressBlock(std::vector<uint8_t>& out, const uint8_t* data, size_t n)
		{
			uint64_t freq[256] = {};
			for (size_t i = 0; i < n; ++i)
				++freq[data[i]];
			int distinct = 0;
			int lastSym = 0;
			for (int s = 0; s < 256; ++s)
				if (freq[s])
				{
					++distinct;
					lastSym = s;
				}
			if (distinct == 1)
			{
				out.push_back(kBlockRun);
				out.push_back(static_cast<uint8_t>(lastSym));
				return;
			}
			uint8_t lengths[256];
			BuildCodeLengths(freq, lengths);
			uint16_t codes[256];
			CanonicalCodes(lengths, codes);
			std::vector<uint8_t> bits;
			bits.reserve(n / 2 + 8);
			uint64_t acc = 0;
			unsigned accBits = 0;
			for (size_t i = 0; i < n; ++i)
			{
				const uint8_t s = data[i];
				acc |= static_cast<uint64_t>(ReverseBits(codes[s], lengths[s])) << accBits;
				accBits += lengths[s];
				while (accBits >= 8)
				{
					bits.push_back(static_cast<uint8_t>(acc));
					acc >>= 8;
					accBits -= 8;
				}
			}
			if (accBits > 0)
				bits.push_back(static_cast<uint8_t>(acc));
			if (bits.size() + 1 + 128 + 4 >= n)
			{
				out.push_back(kBlockRaw);
				out.insert(out.end(), data, data + n);
				return;
			}
			out.push_back(kBlockHuffman);
			for (int s = 0; s < 256; s += 2)
				out.push_back(static_cast<uint8_t>(lengths[s] | (lengths[s + 1] << 4)));
			const uint32_t bl = static_cast<uint32_t>(bits.size());
			for (int i = 0; i < 4; ++i)
				out.push_back(static_cast<uint8_t>(bl >> (8 * i)));
			out.insert(out.end(), bits.begin(), bits.end());
		}

		std::vector<uint8_t> HuffmanCompress(const uint8_t* data, size_t n)
		{
			std::vector<uint8_t> out;
			out.reserve(n / 2 + 16);
			for (size_t off = 0; off < n; off += kHuffBlock)
				HuffmanCompressBlock(out, data + off, std::min(kHuffBlock, n - off));
			return out;
		}

		bool HuffmanDecompress(const uint8_t* in, size_t inSize, uint8_t* out, size_t rawSize)
		{
			size_t ip = 0;
			std::vector<uint16_t> table(size_t(1) << kHuffMaxLen);
			for (size_t op = 0; op < rawSize;)
			{
				const size_t blockSize = std::min(kHuffBlock, rawSize - op);
				if (ip >= inSize)
					return false;
				const uint8_t mode = in[ip++];
				if (mode == kBlockRaw)
				{
					if (inSize - ip < blockSize)
						return false;
					std::memcpy(out + op, in + ip, blockSize);
					ip += blockSize;
				}
				else if (mode == kBlockRun)
				{
					if (ip >= inSize)
						return false;
					std::memset(out + op, in[ip++], blockSize);
				}
				else if (mode == kBlockHuffman)
				{
					if (inSize - ip < 128 + 4)
						return false;
					uint8_t lengths[256];
					for (int s = 0; s < 256; s += 2)
					{
						lengths[s] = in[ip] & 0x0Fu;
						lengths[s + 1] = in[ip] >> 4;
						++ip;
					}
					uint32_t bl = 0;
					for (int i = 0; i < 4; ++i)
						bl |= static_cast<uint32_t>(in[ip++]) << (8 * i);
					if (bl > inSize - ip)
						return false;
					// Inégalité de Kraft : refuse un jeu de longueurs sur-souscrit.
					uint64_t kraft = 0;
					for (int s = 0; s < 256; ++s)
						if (lengths[s])
							kraft += uint64_t(1) << (kHuffMaxLen - lengths[s]);
					if (kraft > (uint64_t(1) << kHuffMaxLen))
						return false;
					uint16_t codes[256];
					CanonicalCodes(lengths, codes);
					std::fill(table.begin(), table.end(), uint16_t(0));
					for (int s = 0; s < 256; ++s)
					{
						const unsigned len = lengths[s];
						if (!len)
							continue;
						const uint32_t rev = ReverseBits(codes[s], len);
						for (uint32_t k = 0; k < (1u << (kHuffMaxLen - len)); ++k)
							table[rev | (k << len)] = static_cast<uint16_t>((len << 8) | s);
					}
					const uint8_t* bits = in + ip;
					const uint64_t totalBits = uint64_t(bl) * 8u;
					uint64_t consumed = 0;
					size_t bp = 0;
					uint64_t acc = 0;
					unsigned accBits = 0;
					for (size_t i = 0; i < blockSize; ++i)
					{
						while (accBits <= 56 && bp < bl)
						{
							acc |= static_cast<uint64_t>(bits[bp++]) << accBits;
							accBits += 8;
						}
						const uint16_t e = table[acc & ((1u << kHuffMaxLen) - 1u)];
						const unsigned len = e >> 8;
						if (len == 0 || consumed + len > totalBits)
							return false;
						out[op + i] = static_cast<uint8_t>(e & 0xFFu);
						acc >>= len;
						accBits = accBits >= len ? accBits - len : 0;
						consumed += len;
					}
					ip += bl;
				}
				else
				{
					return false;
				}
				op += blockSize;
			}
			return true;
		}
	}

	void Delta16Encode(uint8_t* data, size_t size)
	{
		const size_t count = size / 2;
		for (size_t i = count; i-- > 1;)
		{
			const uint16_t cur = static_cast<uint16_t>(data[i * 2] | (data[i * 2 + 1] << 8));
			const uint16_t prv = static_cast<uint16_t>(data[i * 2 - 2] | (data[i * 2 - 1] << 8));
			const uint16_t d = static_cast<uint16_t>(cur - prv);
			data[i * 2] = static_cast<uint8_t>(d);
			data[i * 2 + 1] = static_cast<uint8_t>(d >> 8);
		}
	}

	void Delta16Decode(uint8_t* data, size_t size)
	{
		const size_t count = size / 2;
		for (size_t i = 1; i < count; ++i)
		{
			const uint16_t d = static_cast<uint16_t>(data[i * 2] | (data[i * 2 + 1] << 8));
			const uint16_t prv = static_cast<uint16_t>(data[i * 2 - 2] | (data[i * 2 - 1] << 8));
			const uint16_t cur = static_cast<uint16_t>(d + prv);
			data[i * 2] = static_cast<uint8_t>(cur);
			data[i * 2 + 1] = static_cast<uint8_t>(cur >> 8);
		}
	}

	std::vector<uint8_t> CompressWith(Codec codec, const uint8_t* data, size_t size)
	{
		switch (codec)
		{
		case Codec::Lz:
			return LzCompress(data, size);
		case Codec::Huffman:
			return HuffmanCompress(data, size);
		case Codec::Delta16Huffman:
		{
			std::vector<uint8_t> tmp(data, data + size);
			Delta16Encode(tmp.data(), tmp.size());
			return HuffmanCompress(tmp.data(), tmp.size());
		}
		case Codec::Stored:
		default:
			return std::vector<uint8_t>(data, data + size);
		}
	}

	bool Decompress(Codec codec, const uint8_t* in, size_t inSize, uint8_t* out, size_t rawSize)
	{
		switch (codec)
		{
		case Codec::Stored:
			if (inSize != rawSize)
				return false;
			if (rawSize > 0)
				std::memcpy(out, in, rawSize);
			return true;
		case Codec::Lz:
			return LzDecompress(in, inSize, out, rawSize);
		case Codec::Huffman:
			return HuffmanDecompress(in, inSize, out, rawSize);
		case Codec::Delta16Huffman:
			if (!HuffmanDecompress(in, inSize, out, rawSize))
				return false;
			Delta16Decode(out, rawSize);
			return true;
		default:
			return false;
		}
	}

	Codec PickBestCodec(const uint8_t* data, size_t size, bool tryDelta16, std::vector<uint8_t>& out)
	{
		Codec best = Codec::Stored;
		out.assign(data, data + size);
		if (size < 64)
			return best;
		const Codec candidates[] = { Codec::Lz, Codec::Huffman, Codec::Delta16Huffman };
		for (Codec c : candidates)
		{
			if (c == Codec::Delta16Huffman && !tryDelta16)
				continue;
			std::vector<uint8_t> tmp = CompressWith(c, data, size);
			if (tmp.size() < out.size())
			{
				out = std::move(tmp);
				best = c;
			}
		}
		return best;
	}
}
