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

	namespace
	{
		// ---------------------------------------------------------------------
		// Raster : prédiction MED (LOCO-I) + codeur par plages binaire adaptatif
		// ---------------------------------------------------------------------
		//
		// Flux : varint largeur, varint hauteur, u8 canaux, u8 octets par
		// échantillon (1|2), u8 mode, varint taille d'en-tête, en-tête brut, puis
		// les résidus codés par plages. Mode 1 (plusieurs canaux) : le résidu codé
		// d'un canal est son résidu MED plus ceux des canaux précédents du même
		// pixel, ce qui annule les canaux liés par une somme constante (poids du
		// splat : c0 + c1 + c2 = 255) ; l'encodeur garde le plus petit des deux modes. Les échantillons sont entrelacés par pixel ;
		// chaque canal est prédit sur son propre plan (voisins gauche a, haut b,
		// haut-gauche c) et le résidu (signé, ramené par zigzag) est codé bit à
		// bit sur un arbre de 256 probabilités, choisi selon le canal et l'activité
		// locale |a-c| + |b-c| (6 classes). 16 bits : résidu < 255 codé tel quel,
		// sinon 255 puis les deux octets de (résidu - 255) sur des arbres dédiés.

		constexpr unsigned kRcProbBits = 11;
		constexpr uint32_t kRcProbInit = 1u << (kRcProbBits - 1);
		constexpr unsigned kRcMoveBits = 5;
		constexpr uint32_t kRcTop = 1u << 24;
		constexpr unsigned kRasterClasses = 6;
		constexpr unsigned kRasterMaxChannels = 8;

		/// Codeur par plages (schéma LZMA : probabilités sur 11 bits).
		class RangeEncoder
		{
		public:
			explicit RangeEncoder(std::vector<uint8_t>& out) : m_out(out) {}

			void Bit(uint16_t& p, unsigned bit)
			{
				const uint32_t bound = (m_range >> kRcProbBits) * p;
				if (bit == 0)
				{
					m_range = bound;
					p = static_cast<uint16_t>(p + (((1u << kRcProbBits) - p) >> kRcMoveBits));
				}
				else
				{
					m_low += bound;
					m_range -= bound;
					p = static_cast<uint16_t>(p - (p >> kRcMoveBits));
				}
				while (m_range < kRcTop)
				{
					m_range <<= 8;
					ShiftLow();
				}
			}

			/// Octet sur un arbre de 256 probabilités (p[1..255]).
			void Byte(uint16_t* tree, unsigned value)
			{
				unsigned node = 1;
				for (int i = 7; i >= 0; --i)
				{
					const unsigned bit = (value >> i) & 1u;
					Bit(tree[node], bit);
					node = (node << 1) | bit;
				}
			}

			void Flush()
			{
				for (int i = 0; i < 5; ++i)
					ShiftLow();
			}

		private:
			void ShiftLow()
			{
				if (static_cast<uint32_t>(m_low) < 0xFF000000u || (m_low >> 32) != 0)
				{
					const uint8_t carry = static_cast<uint8_t>(m_low >> 32);
					uint8_t temp = m_cache;
					do
					{
						m_out.push_back(static_cast<uint8_t>(temp + carry));
						temp = 0xFF;
					} while (--m_cacheSize != 0);
					m_cache = static_cast<uint8_t>(m_low >> 24);
				}
				++m_cacheSize;
				m_low = (m_low & 0x00FFFFFFu) << 8;
			}

			std::vector<uint8_t>& m_out;
			uint64_t m_low = 0;
			uint32_t m_range = 0xFFFFFFFFu;
			uint8_t m_cache = 0;
			uint64_t m_cacheSize = 1;
		};

		/// Décodeur par plages ; toute lecture au-delà du flux est signalée.
		class RangeDecoder
		{
		public:
			RangeDecoder(const uint8_t* in, size_t size) : m_in(in), m_size(size)
			{
				for (int i = 0; i < 5; ++i)
					m_code = (m_code << 8) | Next();
			}

			unsigned Bit(uint16_t& p)
			{
				const uint32_t bound = (m_range >> kRcProbBits) * p;
				unsigned bit;
				if (m_code < bound)
				{
					m_range = bound;
					p = static_cast<uint16_t>(p + (((1u << kRcProbBits) - p) >> kRcMoveBits));
					bit = 0;
				}
				else
				{
					m_code -= bound;
					m_range -= bound;
					p = static_cast<uint16_t>(p - (p >> kRcMoveBits));
					bit = 1;
				}
				while (m_range < kRcTop)
				{
					m_range <<= 8;
					m_code = (m_code << 8) | Next();
				}
				return bit;
			}

			unsigned Byte(uint16_t* tree)
			{
				unsigned node = 1;
				for (int i = 0; i < 8; ++i)
					node = (node << 1) | Bit(tree[node]);
				return node - 256;
			}

			/// false si le flux a été lu au-delà de sa fin (données tronquées ou altérées).
			bool Ok() const { return !m_overrun; }

		private:
			uint32_t Next()
			{
				if (m_pos < m_size)
					return m_in[m_pos++];
				m_overrun = true;
				return 0;
			}

			const uint8_t* m_in;
			size_t m_size;
			size_t m_pos = 0;
			uint32_t m_code = 0;
			uint32_t m_range = 0xFFFFFFFFu;
			bool m_overrun = false;
		};

		/// Modèle adaptatif du codec Raster : arbres par canal et par classe d'activité.
		struct RasterModel
		{
			explicit RasterModel(unsigned channels)
				: low(size_t(channels) * kRasterClasses * 256, static_cast<uint16_t>(kRcProbInit))
				, escHi(size_t(channels) * 256, static_cast<uint16_t>(kRcProbInit))
				, escLo(size_t(channels) * 256, static_cast<uint16_t>(kRcProbInit))
			{
			}
			std::vector<uint16_t> low;   ///< résidu (ou 255 = échappement) : canal × classe
			std::vector<uint16_t> escHi; ///< 16 bits : octet haut de (résidu - 255)
			std::vector<uint16_t> escLo; ///< 16 bits : octet bas de (résidu - 255)
		};

		/// Classe d'activité locale (0..5) d'après |a-c| + |b-c|.
		inline unsigned ActivityClass(uint32_t a, uint32_t b, uint32_t c, unsigned shift)
		{
			const uint32_t g = ((a > c ? a - c : c - a) + (b > c ? b - c : c - b)) >> shift;
			if (g == 0)
				return 0;
			if (g < 3)
				return 1;
			if (g < 8)
				return 2;
			if (g < 24)
				return 3;
			if (g < 72)
				return 4;
			return 5;
		}

		/// Prédiction MED (LOCO-I) à partir des voisins gauche, haut, haut-gauche.
		inline uint32_t PredictMed(uint32_t a, uint32_t b, uint32_t c)
		{
			const uint32_t mn = std::min(a, b);
			const uint32_t mx = std::max(a, b);
			if (c >= mx)
				return mn;
			if (c <= mn)
				return mx;
			return a + b - c;
		}

		/// Parcours commun au codeur et au décodeur : appelle \p step(index, pred, classe, canal)
		/// pour chaque échantillon, dans l'ordre, avec les voisins déjà connus.
		/// \p sample(i) renvoie la valeur de l'échantillon i (déjà traité).
		template <typename Sample, typename Step>
		void ForEachSample(uint64_t width, uint64_t height, unsigned channels, unsigned shift, Sample sample, Step step)
		{
			const uint64_t stride = width * channels;
			for (uint64_t y = 0; y < height; ++y)
			{
				for (uint64_t x = 0; x < width; ++x)
				{
					for (unsigned ch = 0; ch < channels; ++ch)
					{
						const uint64_t i = y * stride + x * channels + ch;
						uint32_t pred = 0;
						unsigned cls = 0;
						if (y == 0 && x > 0)
							pred = sample(i - channels);
						else if (y > 0 && x == 0)
							pred = sample(i - stride);
						else if (y > 0)
						{
							const uint32_t a = sample(i - channels);
							const uint32_t b = sample(i - stride);
							const uint32_t c = sample(i - stride - channels);
							pred = PredictMed(a, b, c);
							cls = ActivityClass(a, b, c, shift);
						}
						step(i, pred, cls, ch);
					}
				}
			}
		}

		std::vector<uint8_t> RasterCompressMode(const RasterLayout& l, const uint8_t* data, unsigned mode)
		{
			std::vector<uint8_t> out;
			PutVarint(out, l.width);
			PutVarint(out, l.height);
			out.push_back(static_cast<uint8_t>(l.channels));
			out.push_back(static_cast<uint8_t>(l.bytesPerSample));
			out.push_back(static_cast<uint8_t>(mode));
			PutVarint(out, l.headerSize);
			out.insert(out.end(), data, data + l.headerSize);
			const uint8_t* px = data + l.headerSize;
			RasterModel model(l.channels);
			uint32_t carry = 0; // mode 1 : somme des résidus des canaux précédents du pixel
			RangeEncoder rc(out);
			const bool wide = l.bytesPerSample == 2;
			const uint32_t mask = wide ? 0xFFFFu : 0xFFu;
			auto sample = [&](uint64_t i) -> uint32_t {
				return wide ? static_cast<uint32_t>(px[i * 2] | (px[i * 2 + 1] << 8)) : px[i];
			};
			ForEachSample(l.width, l.height, l.channels, wide ? 4u : 0u, sample,
				[&](uint64_t i, uint32_t pred, unsigned cls, unsigned ch) {
					uint32_t r = (sample(i) - pred) & mask;
					if (mode == 1)
					{
						const uint32_t own = r;
						r = (r + (ch == 0 ? 0u : carry)) & mask;
						carry = ch == 0 ? own : (carry + own) & mask;
					}
					// zigzag du résidu signé
					const int32_t sr = wide ? static_cast<int16_t>(r) : static_cast<int8_t>(r);
					const uint32_t zz = static_cast<uint32_t>((sr << 1) ^ (sr >> 31)) & mask;
					uint16_t* tree = &model.low[(size_t(ch) * kRasterClasses + cls) * 256];
					if (!wide || zz < 255)
					{
						rc.Byte(tree, zz);
						return;
					}
					rc.Byte(tree, 255);
					const uint32_t rest = zz - 255;
					rc.Byte(&model.escHi[size_t(ch) * 256], rest >> 8);
					rc.Byte(&model.escLo[size_t(ch) * 256], rest & 0xFFu);
				});
			rc.Flush();
			return out;
		}

		std::vector<uint8_t> RasterCompress(const RasterLayout& l, const uint8_t* data)
		{
			std::vector<uint8_t> best = RasterCompressMode(l, data, 0);
			if (l.channels > 1)
			{
				std::vector<uint8_t> alt = RasterCompressMode(l, data, 1);
				if (alt.size() < best.size())
					best = std::move(alt);
			}
			return best;
		}

		bool RasterDecompress(const uint8_t* in, size_t inSize, uint8_t* out, size_t rawSize)
		{
			size_t pos = 0;
			uint64_t width = 0, height = 0, headerSize = 0;
			if (!GetVarint(in, inSize, pos, width) || !GetVarint(in, inSize, pos, height) || pos + 3 > inSize)
				return false;
			const unsigned channels = in[pos++];
			const unsigned bps = in[pos++];
			const unsigned mode = in[pos++];
			if (!GetVarint(in, inSize, pos, headerSize))
				return false;
			if (mode > 1 || channels == 0 || channels > kRasterMaxChannels || (bps != 1 && bps != 2) || width == 0 || height == 0
				|| width > (1u << 20) || height > (1u << 20) || headerSize > rawSize
				|| (rawSize - headerSize) / (width * channels * bps) != height
				|| (rawSize - headerSize) % (width * channels * bps) != 0 || inSize - pos < headerSize)
				return false;
			std::memcpy(out, in + pos, static_cast<size_t>(headerSize));
			pos += static_cast<size_t>(headerSize);
			uint8_t* px = out + headerSize;
			RasterModel model(channels);
			RangeDecoder rc(in + pos, inSize - pos);
			uint32_t carry = 0;
			const bool wide = bps == 2;
			const uint32_t mask = wide ? 0xFFFFu : 0xFFu;
			auto sample = [&](uint64_t i) -> uint32_t {
				return wide ? static_cast<uint32_t>(px[i * 2] | (px[i * 2 + 1] << 8)) : px[i];
			};
			ForEachSample(width, height, channels, wide ? 4u : 0u, sample,
				[&](uint64_t i, uint32_t pred, unsigned cls, unsigned ch) {
					uint16_t* tree = &model.low[(size_t(ch) * kRasterClasses + cls) * 256];
					uint32_t zz = rc.Byte(tree);
					if (wide && zz == 255)
					{
						const uint32_t hi = rc.Byte(&model.escHi[size_t(ch) * 256]);
						const uint32_t lo = rc.Byte(&model.escLo[size_t(ch) * 256]);
						zz = (255 + ((hi << 8) | lo)) & mask;
					}
					uint32_t r = ((zz >> 1) ^ (0u - (zz & 1u))) & mask;
					if (mode == 1)
					{
						r = (r - (ch == 0 ? 0u : carry)) & mask;
						carry = ch == 0 ? r : (carry + r) & mask;
					}
					const uint32_t v = (pred + r) & mask;
					if (wide)
					{
						px[i * 2] = static_cast<uint8_t>(v);
						px[i * 2 + 1] = static_cast<uint8_t>(v >> 8);
					}
					else
						px[i] = static_cast<uint8_t>(v);
				});
			return rc.Ok();
		}
	}

	bool RasterLayout::Matches(size_t size) const
	{
		return channels >= 1 && channels <= kRasterMaxChannels && (bytesPerSample == 1 || bytesPerSample == 2) && width > 0
			&& height > 0 && size == headerSize + width * height * channels * bytesPerSample;
	}

	std::vector<uint8_t> CompressRaster(const RasterLayout& layout, const uint8_t* data, size_t size)
	{
		(void)size;
		return RasterCompress(layout, data);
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
		case Codec::Raster:
			return RasterDecompress(in, inSize, out, rawSize);
		default:
			return false;
		}
	}

	Codec PickBestCodec(const uint8_t* data, size_t size, bool tryDelta16, std::vector<uint8_t>& out,
		const RasterLayout* raster)
	{
		Codec best = Codec::Stored;
		out.assign(data, data + size);
		if (size < 64)
			return best;
		if (raster && raster->Matches(size))
		{
			std::vector<uint8_t> tmp = CompressRaster(*raster, data, size);
			if (tmp.size() < out.size())
			{
				out = std::move(tmp);
				best = Codec::Raster;
			}
		}
		const bool isRaster = best == Codec::Raster;
		const Codec candidates[] = { Codec::Huffman, Codec::Lz, Codec::Delta16Huffman };
		for (Codec c : candidates)
		{
			if (c == Codec::Delta16Huffman && (!tryDelta16 || isRaster))
				continue;
			// Image : le dictionnaire (lent) ne gagne que sur les images presque vides
			// (meilleur résultat déjà au-delà de 8:1) ; inutile de l'essayer sinon.
			if (c == Codec::Lz && isRaster && out.size() * 8 > size)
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
