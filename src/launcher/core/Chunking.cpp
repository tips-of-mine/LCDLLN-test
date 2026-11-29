// Découpage des fichiers en blocs (voir Chunking.h).
#include "src/launcher/core/Chunking.h"

#include <algorithm>
#include <array>

namespace lcdlln::launcher
{
	namespace
	{
		/// Table « gear » : 256 valeurs pseudo-aléatoires 64 bits, dérivées d'une graine
		/// fixe par splitmix64. FIGÉE : la changer modifierait tous les découpages et
		/// empêcherait la réutilisation des blocs déjà publiés et déjà installés.
		std::array<uint64_t, 256> MakeGearTable()
		{
			std::array<uint64_t, 256> t{};
			uint64_t x = 0x4C43444C4C4E2D41ull; // « LCDLLN-A »
			for (uint64_t& v : t)
			{
				x += 0x9E3779B97F4A7C15ull;
				uint64_t z = x;
				z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
				z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
				v = z ^ (z >> 31);
			}
			return t;
		}

		const std::array<uint64_t, 256>& GearTable()
		{
			static const std::array<uint64_t, 256> table = MakeGearTable();
			return table;
		}

		// Masques à la FastCDC (« normalized chunking ») : plus exigeant avant la taille
		// visée (22 bits), plus permissif après (18 bits), ce qui resserre la
		// distribution des tailles autour de kCdcAvgSize (2^20). Bits pris dans la moitié
		// haute du hachage, la mieux mélangée par le décalage.
		constexpr uint64_t kMaskStrict = ((1ull << 22) - 1) << 40;
		constexpr uint64_t kMaskLoose = ((1ull << 18) - 1) << 40;

		/// Longueur du prochain bloc commençant en \p data (\p size octets restants).
		size_t NextCut(const uint8_t* data, size_t size)
		{
			if (size <= kCdcMinSize)
				return size;
			const auto& gear = GearTable();
			const size_t limit = std::min(size, kCdcMaxSize);
			const size_t normal = std::min(limit, kCdcAvgSize);
			uint64_t hash = 0;
			size_t i = kCdcMinSize;
			for (; i < normal; ++i)
			{
				hash = (hash << 1) + gear[data[i]];
				if ((hash & kMaskStrict) == 0)
					return i + 1;
			}
			for (; i < limit; ++i)
			{
				hash = (hash << 1) + gear[data[i]];
				if ((hash & kMaskLoose) == 0)
					return i + 1;
			}
			return limit;
		}
	}

	std::vector<ChunkSpan> CdcChunks(const uint8_t* data, size_t size)
	{
		std::vector<ChunkSpan> out;
		size_t pos = 0;
		while (pos < size)
		{
			const size_t len = NextCut(data + pos, size - pos);
			out.push_back({ pos, len });
			pos += len;
		}
		return out;
	}

	std::vector<ChunkSpan> FixedChunks(size_t size, size_t blockSize)
	{
		std::vector<ChunkSpan> out;
		if (blockSize == 0)
			blockSize = kFixedBlockSize;
		for (size_t pos = 0; pos < size; pos += blockSize)
			out.push_back({ pos, std::min(blockSize, size - pos) });
		return out;
	}
}
