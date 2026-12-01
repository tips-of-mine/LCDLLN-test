// NewsImages — décodage WIC et cache disque des images d'actualités (voir NewsImages.h).

#include "src/launcher/win/NewsImages.h"

#include "src/launcher/core/Sha256.h"
#include "src/launcher/win/HttpClientWin.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objbase.h>
#include <wincodec.h>

#include <fstream>
#include <set>
#include <system_error>

namespace fs = std::filesystem;

namespace lcdlln::launcher::win
{
	namespace
	{
		/// Pointeur COM libéré automatiquement (évite une dépendance à WRL).
		template <typename T>
		struct Com
		{
			T* p = nullptr;
			Com() = default;
			Com(const Com&) = delete;
			Com& operator=(const Com&) = delete;
			~Com()
			{
				if (p)
					p->Release();
			}
			T** Out() { return &p; }
			T* operator->() const { return p; }
		};

		/// Côté maximal accepté avant réduction (le portail limite à 4096).
		constexpr uint32_t kMaxSourceSide = 8192;

		/// Lit un fichier du cache. \return false s'il est absent, vide ou trop gros.
		bool ReadCached(const fs::path& p, std::vector<uint8_t>& out)
		{
			std::error_code ec;
			const auto size = fs::file_size(p, ec);
			if (ec || size == 0 || size > kNewsImageMaxBytes)
				return false;
			std::ifstream in(p, std::ios::binary);
			out.resize(static_cast<size_t>(size));
			return static_cast<bool>(in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size)));
		}

		/// Écrit un fichier du cache via un fichier temporaire (jamais de fichier à moitié écrit).
		void WriteCached(const fs::path& p, const std::vector<uint8_t>& data)
		{
			const fs::path tmp = p.string() + ".tmp";
			{
				std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
				if (!out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size())))
					return;
			}
			std::error_code ec;
			fs::rename(tmp, p, ec);
			if (ec)
				fs::remove(tmp, ec);
		}
	}

	ImageHandle DecodeImageWic(const std::vector<uint8_t>& bytes, uint32_t maxSide)
	{
		if (bytes.empty() || bytes.size() > kNewsImageMaxBytes || maxSide == 0)
			return nullptr;
		Com<IWICImagingFactory> factory;
		if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.Out()))))
			return nullptr;
		Com<IWICStream> stream;
		if (FAILED(factory->CreateStream(stream.Out()))
			|| FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data()), static_cast<DWORD>(bytes.size()))))
			return nullptr;
		Com<IWICBitmapDecoder> decoder;
		if (FAILED(factory->CreateDecoderFromStream(stream.p, nullptr, WICDecodeMetadataCacheOnDemand, decoder.Out())))
			return nullptr;
		// Seuls PNG et JPEG sont attendus du portail : tout autre codec est refusé.
		GUID container{};
		if (FAILED(decoder->GetContainerFormat(&container))
			|| (container != GUID_ContainerFormatPng && container != GUID_ContainerFormatJpeg))
			return nullptr;
		Com<IWICBitmapFrameDecode> frame;
		if (FAILED(decoder->GetFrame(0, frame.Out())))
			return nullptr;
		UINT w = 0, h = 0;
		if (FAILED(frame->GetSize(&w, &h)) || w == 0 || h == 0 || w > kMaxSourceSide || h > kMaxSourceSide)
			return nullptr;

		IWICBitmapSource* source = frame.p;
		Com<IWICBitmapScaler> scaler;
		UINT outW = w, outH = h;
		if (w > maxSide || h > maxSide)
		{
			const double k = static_cast<double>(maxSide) / static_cast<double>(w > h ? w : h);
			outW = static_cast<UINT>(w * k + 0.5);
			outH = static_cast<UINT>(h * k + 0.5);
			if (outW == 0) outW = 1;
			if (outH == 0) outH = 1;
			if (FAILED(factory->CreateBitmapScaler(scaler.Out()))
				|| FAILED(scaler->Initialize(frame.p, outW, outH, WICBitmapInterpolationModeFant)))
				return nullptr;
			source = scaler.p;
		}
		Com<IWICFormatConverter> converter;
		if (FAILED(factory->CreateFormatConverter(converter.Out()))
			|| FAILED(converter->Initialize(source, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0,
				WICBitmapPaletteTypeCustom)))
			return nullptr;

		auto img = std::make_shared<DecodedImage>();
		img->width = outW;
		img->height = outH;
		img->rgba.resize(static_cast<size_t>(outW) * outH * 4);
		if (FAILED(converter->CopyPixels(nullptr, outW * 4, static_cast<UINT>(img->rgba.size()), img->rgba.data())))
			return nullptr;
		return img;
	}

	std::vector<std::vector<ImageHandle>> LoadNewsImages(const fs::path& cacheDir,
		const std::vector<std::vector<std::string>>& urls, const std::atomic<bool>& cancel)
	{
		std::vector<std::vector<ImageHandle>> out(urls.size());
		const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		std::error_code ec;
		fs::create_directories(cacheDir, ec);
		std::set<std::string> used; // noms de fichiers du cache encore utiles
		for (size_t i = 0; i < urls.size(); ++i)
		{
			for (const std::string& url : urls[i])
			{
				ImageHandle img;
				if (!cancel)
				{
					// Nom du cache : empreinte de l'adresse (le portail ne réutilise jamais un nom).
					const std::string name = Sha256Hex(url.data(), url.size()) + ".img";
					used.insert(name);
					const fs::path p = cacheDir / name;
					std::vector<uint8_t> bytes;
					if (!ReadCached(p, bytes))
					{
						std::string err;
						bytes.clear();
						if (HttpGet(url, 0, 0, bytes, err, nullptr, cancel, kNewsImageMaxBytes) && !bytes.empty())
							WriteCached(p, bytes);
						else
							bytes.clear();
					}
					if (!bytes.empty())
						img = DecodeImageWic(bytes, kNewsImageMaxSide);
				}
				out[i].push_back(std::move(img));
			}
		}
		// Nettoyage : images d'actualités qui ne sont plus affichées.
		if (!cancel)
		{
			try
			{
				for (const auto& entry : fs::directory_iterator(cacheDir, ec))
				{
					const fs::path& p = entry.path();
					if (entry.is_regular_file(ec) && p.extension() == ".img" && !used.count(p.filename().string()))
						fs::remove(p, ec);
				}
			}
			catch (const fs::filesystem_error&)
			{
				// Cache non nettoyable (dossier verrouillé) : sans conséquence, nouvel essai au prochain lancement.
			}
		}
		if (SUCCEEDED(co))
			CoUninitialize();
		return out;
	}
}
