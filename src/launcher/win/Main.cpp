// lcdlln_launcher — point d'entrée et interface du launcher Windows (LAUNCHER.16/18).
//
// Fenêtre sans cadre Windows (barre de titre dessinée par le launcher, déplaçable),
// rendue avec Dear ImGui — déjà utilisée par le jeu — sur Direct3D 11 (API
// système). Palette « or_royal » du jeu (src/client/render/LnTheme.h) pour rester
// cohérent avec l'écran de connexion. Police Segoe UI du système (aucune police
// embarquée). Textes en français, rassemblés dans kText pour la localisation.
//
// Disposition (maquette validée le 28/11/2026, docs/LAUNCHER.md) :
//   barre de titre : nom du jeu, canal, Paramètres, Réduire, Fermer ;
//   gauche  : onglets « Actualités » (portail, vignettes d'images) et « Mises à jour » (journal) ;
//   droite  : versions installée / disponible, statut du serveur, launcher ;
//   bas     : état, barre de progression (volume, débit, temps restant), bouton principal.

#include "src/client/render/LnTheme.h"
#include "src/launcher/win/LauncherApp.h"

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11.h>
#include <shellapi.h>

#include <chrono>
#include <cstdio>
#include <ctime>
#include <map>
#include <memory>
#include <string>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace
{
	using namespace lcdlln::launcher;
	using namespace lcdlln::launcher::win;

	constexpr int kWidth = 1100;
	constexpr int kHeight = 640;
	constexpr float kTitleHeight = 44.0f;
	constexpr float kTitleButtonsWidth = 260.0f; ///< Zone des boutons non déplaçable.

	/// Textes de l'interface (point d'entrée unique pour une future traduction).
	struct UiText
	{
		const char* title = "Les Chroniques de la Lune Noire";
		const char* settings = "Paramètres";
		const char* minimize = "_";
		const char* close = "X";
		const char* news = "Mises à jour";
		const char* portalNews = "Actualités";
		const char* readMore = "En savoir plus";
		const char* noNews = "Aucune actualité pour le moment.";
		const char* installed = "Version installée";
		const char* available = "Version disponible";
		const char* none = "aucune";
		const char* server = "Serveur";
		const char* online = "En ligne";
		const char* offline = "Hors ligne";
		const char* maintenance = "Maintenance";
		const char* unknown = "Inconnu";
		const char* unreachable = "Injoignable";
		const char* maintenanceNow = "Maintenance en cours jusqu'%s %s";
		const char* maintenanceNext = "Maintenance prévue le %s, %s – %s";
		const char* maintenancePlay = "Maintenance en cours : la connexion au jeu peut être refusée jusqu'%s %s.";
		const char* launcher = "Launcher";
		const char* launcherDev = "version de développement";
		const char* play = "Jouer";
		const char* update = "Mettre à jour";
		const char* install = "Installer";
		const char* retry = "Réessayer";
		const char* cancel = "Annuler";
		const char* wait = "Patientez…";
		const char* channel = "Canal";
		const char* channelLive = "Live";
		const char* channelTest = "Test (réservé à l'équipe)";
		const char* limit = "Limite de débit (Mo/s, 0 = illimitée)";
		const char* closeOnPlay = "Fermer le launcher au lancement du jeu";
		const char* repair = "Vérifier et réparer";
		const char* closeDialog = "Fermer";
		const char* diskLow = "Espace disque insuffisant";
		const char* installDir = "Dossier d'installation";
		const char* installHint = "Le jeu s'installe à côté du launcher : placez lcdlln_launcher.exe dans le dossier voulu avant d'installer.";
	};
	const UiText kText;

	ID3D11Device* g_device = nullptr;
	ID3D11DeviceContext* g_context = nullptr;
	IDXGISwapChain* g_swapChain = nullptr;
	ID3D11RenderTargetView* g_target = nullptr;
	HWND g_hwnd = nullptr;
	float g_scale = 1.0f; ///< Facteur DPI du moniteur principal (tailles de l'interface).

	/// (Re)crée la vue de rendu du tampon d'échange.
	void CreateRenderTarget()
	{
		ID3D11Texture2D* back = nullptr;
		g_swapChain->GetBuffer(0, IID_PPV_ARGS(&back));
		if (back)
		{
			g_device->CreateRenderTargetView(back, nullptr, &g_target);
			back->Release();
		}
	}

	void CleanupRenderTarget()
	{
		if (g_target)
		{
			g_target->Release();
			g_target = nullptr;
		}
	}

	/// Initialise Direct3D 11 (matériel, sinon WARP logiciel). \return false si impossible.
	bool CreateDevice(HWND hwnd)
	{
		DXGI_SWAP_CHAIN_DESC sd{};
		sd.BufferCount = 2;
		sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		sd.BufferDesc.RefreshRate.Numerator = 60;
		sd.BufferDesc.RefreshRate.Denominator = 1;
		sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
		sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		sd.OutputWindow = hwnd;
		sd.SampleDesc.Count = 1;
		sd.Windowed = TRUE;
		sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
		const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
		D3D_FEATURE_LEVEL got{};
		HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION,
			&sd, &g_swapChain, &g_device, &got, &g_context);
		if (hr == DXGI_ERROR_UNSUPPORTED)
			hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd,
				&g_swapChain, &g_device, &got, &g_context);
		if (FAILED(hr))
			return false;
		CreateRenderTarget();
		return true;
	}

	void CleanupDevice()
	{
		CleanupRenderTarget();
		if (g_swapChain) { g_swapChain->Release(); g_swapChain = nullptr; }
		if (g_context) { g_context->Release(); g_context = nullptr; }
		if (g_device) { g_device->Release(); g_device = nullptr; }
	}

	/// Procédure de fenêtre : ImGui d'abord ; la bande de titre (hors boutons) déplace la fenêtre.
	LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
			return true;
		switch (msg)
		{
		case WM_NCHITTEST:
		{
			POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
			ScreenToClient(hwnd, &pt);
			RECT rc;
			GetClientRect(hwnd, &rc);
			const float scale = g_scale;
			if (pt.y >= 0 && pt.y < static_cast<LONG>(kTitleHeight * scale)
				&& pt.x < rc.right - static_cast<LONG>(kTitleButtonsWidth * scale))
				return HTCAPTION;
			return HTCLIENT;
		}
		case WM_SIZE:
			if (g_device && wParam != SIZE_MINIMIZED)
			{
				CleanupRenderTarget();
				g_swapChain->ResizeBuffers(0, LOWORD(lParam), HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
				CreateRenderTarget();
			}
			return 0;
		case WM_SYSCOMMAND:
			if ((wParam & 0xfff0) == SC_KEYMENU)
				return 0;
			break;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcW(hwnd, msg, wParam, lParam);
	}

	ImVec4 Col(const LnTheme::Rgba& c, float a = 1.0f)
	{
		return ImVec4(c.r, c.g, c.b, c.a * a);
	}

	/// Applique la palette or_royal du jeu au style ImGui.
	void ApplyTheme()
	{
		const LnTheme::Palette& p = LnTheme::detail::kOrRoyal;
		ImGuiStyle& s = ImGui::GetStyle();
		s.WindowRounding = 0.0f;
		s.FrameRounding = 4.0f;
		s.FramePadding = ImVec2(12, 8);
		s.ItemSpacing = ImVec2(10, 8);
		s.WindowBorderSize = 0.0f;
		s.PopupRounding = 6.0f;
		ImVec4* c = s.Colors;
		c[ImGuiCol_Text] = Col(p.text);
		c[ImGuiCol_TextDisabled] = Col(p.muted);
		c[ImGuiCol_WindowBg] = Col(p.background);
		c[ImGuiCol_ChildBg] = Col(p.surface);
		c[ImGuiCol_PopupBg] = Col(p.panel);
		c[ImGuiCol_Border] = Col(p.border);
		c[ImGuiCol_FrameBg] = Col(p.panel);
		c[ImGuiCol_FrameBgHovered] = Col(p.border);
		c[ImGuiCol_FrameBgActive] = Col(p.border);
		c[ImGuiCol_Button] = Col(p.panel);
		c[ImGuiCol_ButtonHovered] = Col(p.border);
		c[ImGuiCol_ButtonActive] = Col(p.secondary);
		c[ImGuiCol_PlotHistogram] = Col(p.primary);
		c[ImGuiCol_CheckMark] = Col(p.accent);
		c[ImGuiCol_SliderGrab] = Col(p.accent);
		c[ImGuiCol_SliderGrabActive] = Col(p.accent);
		c[ImGuiCol_Header] = Col(p.border);
		c[ImGuiCol_HeaderHovered] = Col(p.secondary);
		c[ImGuiCol_Separator] = Col(p.border);
		c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.55f);
	}

	/// « 3,2 Go » / « 512 Mo ».
	std::string FormatBytes(uint64_t b)
	{
		char buf[32];
		if (b >= (1ull << 30))
			std::snprintf(buf, sizeof(buf), "%.1f Go", b / double(1ull << 30));
		else
			std::snprintf(buf, sizeof(buf), "%.0f Mo", b / double(1ull << 20));
		std::string s = buf;
		for (char& ch : s)
			if (ch == '.')
				ch = ',';
		return s;
	}

	/// Mesure du débit réseau (moyenne glissante sur ~2 s).
	struct SpeedMeter
	{
		uint64_t lastBytes = 0;
		std::chrono::steady_clock::time_point lastTime = std::chrono::steady_clock::now();
		double bytesPerSecond = 0.0;

		void Sample(uint64_t totalBytes)
		{
			const auto now = std::chrono::steady_clock::now();
			const double dt = std::chrono::duration<double>(now - lastTime).count();
			if (dt < 0.5)
				return;
			const double inst = totalBytes >= lastBytes ? (totalBytes - lastBytes) / dt : 0.0;
			bytesPerSecond = bytesPerSecond <= 0.0 ? inst : bytesPerSecond * 0.75 + inst * 0.25;
			lastBytes = totalBytes;
			lastTime = now;
		}
	};

	/// Date et heure locales d'un instant UTC (affichage des maintenances).
	struct LocalTime
	{
		std::string date;          ///< « jj/mm »
		std::string hm;            ///< « HH:MM »
		bool sameDayAsNow = false; ///< Même jour local qu'aujourd'hui.
	};

	/// Convertit un instant (secondes depuis 1970, UTC) en heure locale de Windows.
	LocalTime ToLocalTime(int64_t utc)
	{
		LocalTime out;
		const std::time_t t = static_cast<std::time_t>(utc);
		const std::time_t now = std::time(nullptr);
		std::tm lt{}, ln{};
		if (localtime_s(&lt, &t) != 0 || localtime_s(&ln, &now) != 0)
			return out;
		char buf[16];
		std::snprintf(buf, sizeof(buf), "%02d/%02d", lt.tm_mday, lt.tm_mon + 1);
		out.date = buf;
		std::snprintf(buf, sizeof(buf), "%02d:%02d", lt.tm_hour, lt.tm_min);
		out.hm = buf;
		out.sameDayAsNow = lt.tm_year == ln.tm_year && lt.tm_yday == ln.tm_yday;
		return out;
	}

	/// Texte d'une plage de maintenance : « en cours jusqu'à … » ou « prévue le … ».
	std::string DescribeMaintenance(const MaintenanceWindow& w)
	{
		const LocalTime s = ToLocalTime(w.start);
		const LocalTime e = ToLocalTime(w.end);
		char buf[192];
		if (w.active)
			std::snprintf(buf, sizeof(buf), kText.maintenanceNow, e.sameDayAsNow ? "à" : "au",
				e.sameDayAsNow ? e.hm.c_str() : (e.date + " " + e.hm).c_str());
		else
			std::snprintf(buf, sizeof(buf), kText.maintenanceNext, s.date.c_str(), s.hm.c_str(),
				s.date == e.date ? e.hm.c_str() : (e.date + " " + e.hm).c_str());
		return buf;
	}

	/// Ouvre une adresse https:// dans le navigateur par défaut (lien d'actualité).
	/// Le flux est déjà filtré (ParseNewsFeed) ; le préfixe est contrôlé de nouveau ici.
	void OpenHttpsLink(const std::string& url)
	{
		if (url.rfind("https://", 0) != 0)
			return;
		const int n = MultiByteToWideChar(CP_UTF8, 0, url.data(), static_cast<int>(url.size()), nullptr, 0);
		if (n <= 0)
			return;
		std::wstring w(static_cast<size_t>(n), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, url.data(), static_cast<int>(url.size()), w.data(), n);
		ShellExecuteW(g_hwnd, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
	}

	/// Onglet « Mises à jour » : 5 dernières entrées du journal des versions.
	void DrawJournal(const std::vector<NewsItem>& news)
	{
		if (news.empty())
			ImGui::TextDisabled("%s", kText.noNews);
		for (const NewsItem& n : news)
		{
			ImGui::TextDisabled("%s  ·  %s  ·  %s", n.date.c_str(), n.version.c_str(), n.domain.c_str());
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextUnformatted(n.text.c_str());
			ImGui::PopTextWrapPos();
			ImGui::Spacing();
		}
	}

	/// Textures Direct3D des images d'actualités (fil principal uniquement).
	/// Recréées quand le lot d'images change (LauncherSnapshot::newsImagesGeneration).
	struct NewsTextures
	{
		uint32_t generation = UINT32_MAX;
		std::map<const DecodedImage*, ID3D11ShaderResourceView*> views; ///< nullptr = création échouée.

		/// Libère toutes les textures. Doit précéder la libération du périphérique D3D.
		void Reset()
		{
			for (auto& [img, view] : views)
				if (view)
					view->Release();
			views.clear();
		}
	};
	NewsTextures g_newsTextures;
	ImageHandle g_zoomImage;      ///< Image agrandie (gardée en vie tant que la vue est ouverte).
	bool g_zoomRequested = false; ///< Ouvrir la vue agrandie à la prochaine image.
	int g_zoomOpenedFrame = -1;   ///< Image ImGui de l'ouverture (le clic d'ouverture ne ferme pas la vue).

	/// Texture d'une image (créée au premier affichage).
	/// \return nullptr si l'image est absente ou si Direct3D a refusé la texture.
	/// Contrainte : fil principal (g_device), après CreateDevice.
	ID3D11ShaderResourceView* NewsTexture(const ImageHandle& img)
	{
		if (!img || !g_device || img->width == 0 || img->height == 0)
			return nullptr;
		auto it = g_newsTextures.views.find(img.get());
		if (it != g_newsTextures.views.end())
			return it->second;
		ID3D11ShaderResourceView* view = nullptr;
		D3D11_TEXTURE2D_DESC desc{};
		desc.Width = img->width;
		desc.Height = img->height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_IMMUTABLE;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		D3D11_SUBRESOURCE_DATA data{ img->rgba.data(), img->width * 4, 0 };
		ID3D11Texture2D* tex = nullptr;
		if (SUCCEEDED(g_device->CreateTexture2D(&desc, &data, &tex)))
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC vd{};
			vd.Format = desc.Format;
			vd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
			vd.Texture2D.MipLevels = 1;
			if (FAILED(g_device->CreateShaderResourceView(tex, &vd, &view)))
				view = nullptr;
			tex->Release();
		}
		g_newsTextures.views[img.get()] = view;
		return view;
	}

	ImTextureID ToTextureId(ID3D11ShaderResourceView* view)
	{
		return static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(view));
	}

	/// Onglet « Actualités » : annonces du portail (titre, date, texte, lien facultatif,
	/// vignettes des images ; un clic sur une vignette ouvre la vue agrandie).
	/// \param images Images décodées par actualité (peut être plus courte que \p news pendant le chargement).
	/// \param scale  Facteur DPI de l'interface.
	void DrawPortalNews(const std::vector<PortalNews>& news, const std::vector<std::vector<ImageHandle>>& images,
		const LnTheme::Palette& p, float scale)
	{
		const float thumbHeight = 64.0f * scale;
		const float thumbMaxWidth = 160.0f * scale;
		for (size_t i = 0; i < news.size(); ++i)
		{
			const PortalNews& n = news[i];
			ImGui::PushID(static_cast<int>(i));
			ImGui::TextDisabled("%s", n.date.c_str());
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextColored(Col(p.accent), "%s", n.title.c_str());
			ImGui::TextUnformatted(n.text.c_str());
			ImGui::PopTextWrapPos();
			if (i < images.size())
			{
				bool first = true;
				for (size_t k = 0; k < images[i].size(); ++k)
				{
					const ImageHandle& img = images[i][k];
					ID3D11ShaderResourceView* view = NewsTexture(img);
					if (!view)
						continue;
					float w = thumbHeight * static_cast<float>(img->width) / static_cast<float>(img->height);
					float h = thumbHeight;
					if (w > thumbMaxWidth)
					{
						h *= thumbMaxWidth / w;
						w = thumbMaxWidth;
					}
					// Retour à la ligne quand la vignette dépasse la largeur du panneau.
					if (!first)
					{
						const float right = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + w;
						if (right < ImGui::GetWindowPos().x + ImGui::GetContentRegionMax().x)
							ImGui::SameLine();
					}
					first = false;
					ImGui::PushID(static_cast<int>(k));
					if (ImGui::ImageButton("##thumb", ToTextureId(view), ImVec2(w, h)))
					{
						g_zoomImage = img;
						g_zoomRequested = true;
					}
					ImGui::PopID();
				}
			}
			if (!n.link.empty() && ImGui::SmallButton(kText.readMore))
				OpenHttpsLink(n.link);
			ImGui::Spacing();
			ImGui::PopID();
		}
	}

	/// Vue agrandie d'une image d'actualité (fenêtre modale ; clic ou Échap pour fermer).
	void DrawZoomedImage(const ImGuiIO& io)
	{
		if (g_zoomRequested)
		{
			ImGui::OpenPopup("##newsZoom");
			g_zoomRequested = false;
			g_zoomOpenedFrame = ImGui::GetFrameCount();
		}
		ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("##newsZoom", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize))
			return;
		ID3D11ShaderResourceView* view = NewsTexture(g_zoomImage);
		if (view)
		{
			const float maxW = io.DisplaySize.x * 0.85f;
			const float maxH = io.DisplaySize.y * 0.85f;
			float w = static_cast<float>(g_zoomImage->width);
			float h = static_cast<float>(g_zoomImage->height);
			const float k = (w / maxW > h / maxH) ? maxW / w : maxH / h;
			if (k < 1.0f)
			{
				w *= k;
				h *= k;
			}
			ImGui::Image(ToTextureId(view), ImVec2(w, h));
		}
		// Fermeture par un clic ultérieur seulement : celui qui a ouvert la vue est ignoré.
		const bool laterClick = ImGui::GetFrameCount() > g_zoomOpenedFrame && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
		if (!view || laterClick || ImGui::IsKeyPressed(ImGuiKey_Escape))
		{
			ImGui::CloseCurrentPopup();
			g_zoomImage.reset();
		}
		ImGui::EndPopup();
	}

	/// Dessine une image complète du launcher.
	void DrawFrame(LauncherApp& app, SpeedMeter& speed, LauncherSettings& editSettings, bool& openSettings, std::string& playError)
	{
		const LnTheme::Palette& p = LnTheme::detail::kOrRoyal;
		const LauncherSnapshot snap = app.Snapshot();
		const InstallProgress& prog = app.Progress();
		ImGuiIO& io = ImGui::GetIO();
		const float scale = g_scale;
		// Nouveau lot d'images d'actualités : anciennes textures libérées, recréées à l'affichage.
		if (snap.newsImagesGeneration != g_newsTextures.generation)
		{
			g_newsTextures.Reset();
			g_newsTextures.generation = snap.newsImagesGeneration;
		}

		ImGui::SetNextWindowPos(ImVec2(0, 0));
		ImGui::SetNextWindowSize(io.DisplaySize);
		ImGui::Begin("##launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_NoBringToFrontOnFocus);

		// --- Barre de titre ---------------------------------------------------
		ImDrawList* dl = ImGui::GetWindowDrawList();
		dl->AddRectFilled(ImVec2(0, 0), ImVec2(io.DisplaySize.x, kTitleHeight * scale), ImGui::GetColorU32(Col(p.surface)));
		ImGui::SetCursorPos(ImVec2(16 * scale, 11 * scale));
		ImGui::TextColored(Col(p.accent), "%s", kText.title);
		ImGui::SameLine();
		const bool test = snap.settings.channel == "test";
		ImGui::TextColored(test ? Col(p.warning) : Col(p.success), "  %s", test ? kText.channelTest : kText.channelLive);
		ImGui::SameLine(io.DisplaySize.x - (kTitleButtonsWidth - 10) * scale);
		ImGui::SetCursorPosY(6 * scale);
		if (ImGui::Button(kText.settings))
		{
			editSettings = snap.settings;
			openSettings = true;
		}
		ImGui::SameLine();
		if (ImGui::Button(kText.minimize, ImVec2(36 * scale, 0)))
			ShowWindow(g_hwnd, SW_MINIMIZE);
		ImGui::SameLine();
		if (ImGui::Button(kText.close, ImVec2(36 * scale, 0)))
			PostMessageW(g_hwnd, WM_CLOSE, 0, 0);

		// --- Corps : journal (gauche) et informations (droite) ----------------
		const float bottomHeight = 110 * scale;
		const float bodyTop = (kTitleHeight + 12) * scale;
		const float bodyHeight = io.DisplaySize.y - bodyTop - bottomHeight - 12 * scale;
		const float leftWidth = io.DisplaySize.x * 0.6f - 24 * scale;
		ImGui::SetCursorPos(ImVec2(16 * scale, bodyTop));
		ImGui::BeginChild("##news", ImVec2(leftWidth, bodyHeight), ImGuiChildFlags_Borders);
		// Onglets « Actualités » (portail) et « Mises à jour » (journal) ; journal seul
		// quand le portail ne répond pas ou n'a rien publié.
		if (!snap.portalNews.empty())
		{
			if (ImGui::BeginTabBar("##newsTabs"))
			{
				if (ImGui::BeginTabItem(kText.portalNews))
				{
					DrawPortalNews(snap.portalNews, snap.portalNewsImages, p, scale);
					ImGui::EndTabItem();
				}
				if (ImGui::BeginTabItem(kText.news))
				{
					DrawJournal(snap.news);
					ImGui::EndTabItem();
				}
				ImGui::EndTabBar();
			}
		}
		else
		{
			ImGui::TextColored(Col(p.accent), "%s", kText.news);
			ImGui::Separator();
			DrawJournal(snap.news);
		}
		ImGui::EndChild();
		DrawZoomedImage(io);

		ImGui::SetCursorPos(ImVec2(16 * scale + leftWidth + 16 * scale, bodyTop));
		ImGui::BeginChild("##info", ImVec2(io.DisplaySize.x - leftWidth - 48 * scale, bodyHeight), ImGuiChildFlags_Borders);
		ImGui::TextDisabled("%s", kText.installed);
		ImGui::Text("%s", snap.installedVersion.empty() ? kText.none : snap.installedVersion.c_str());
		ImGui::Spacing();
		ImGui::TextDisabled("%s", kText.available);
		ImGui::Text("%s", snap.availableVersion.empty() ? "—" : snap.availableVersion.c_str());
		ImGui::Spacing();
		ImGui::TextDisabled("%s", kText.server);
		{
			ImVec4 dot = Col(p.muted);
			const char* label = kText.unknown;
			if (snap.server == ServerStatus::Online) { dot = Col(p.success); label = kText.online; }
			else if (snap.server == ServerStatus::Offline) { dot = Col(p.errorCol); label = kText.offline; }
			else if (snap.server == ServerStatus::Maintenance) { dot = Col(p.warning); label = kText.maintenance; }
			else if (snap.server == ServerStatus::Unreachable) { dot = Col(p.errorCol); label = kText.unreachable; }
			const ImVec2 pos = ImGui::GetCursorScreenPos();
			const float r = 5 * scale;
			ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(pos.x + r, pos.y + ImGui::GetTextLineHeight() * 0.5f), r,
				ImGui::GetColorU32(dot));
			ImGui::Dummy(ImVec2(r * 2 + 6 * scale, ImGui::GetTextLineHeight()));
			ImGui::SameLine();
			ImGui::Text("%s", label);
			if (snap.maintenance)
			{
				ImGui::PushTextWrapPos(0.0f);
				ImGui::TextColored(Col(p.warning), "%s", DescribeMaintenance(*snap.maintenance).c_str());
				if (!snap.maintenance->message.empty())
					ImGui::TextDisabled("%s", snap.maintenance->message.c_str());
				ImGui::PopTextWrapPos();
			}
		}
		ImGui::Spacing();
		ImGui::TextDisabled("%s", kText.installDir);
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextUnformatted(snap.installDir.c_str());
		if (!snap.gameInstalled)
			ImGui::TextColored(Col(p.warning), "%s", kText.installHint);
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		ImGui::TextDisabled("%s", kText.launcher);
		if (snap.launcherIsDev)
			ImGui::Text("%s", kText.launcherDev);
		else if (snap.launcherBuild != 0)
			ImGui::Text("L-%u", snap.launcherBuild);
		else
			ImGui::Text("—");
		ImGui::EndChild();

		// --- Bas : état, progression, bouton principal ------------------------
		const float barTop = io.DisplaySize.y - bottomHeight;
		dl->AddRectFilled(ImVec2(0, barTop), io.DisplaySize, ImGui::GetColorU32(Col(p.surface)));
		const float buttonWidth = 200 * scale;
		ImGui::SetCursorPos(ImVec2(16 * scale, barTop + 16 * scale));
		ImGui::BeginGroup();
		const bool failed = snap.state == LauncherState::Error;
		ImGui::PushTextWrapPos(io.DisplaySize.x - buttonWidth - 48 * scale);
		if (failed)
			ImGui::TextColored(Col(p.errorCol), "%s", snap.message.c_str());
		else
			ImGui::TextUnformatted(snap.message.c_str());
		ImGui::PopTextWrapPos();
		const int phase = prog.phase.load();
		const bool busy = snap.state == LauncherState::Updating || snap.state == LauncherState::Checking;
		float fraction = 0.0f;
		std::string detail;
		if (busy)
		{
			const uint64_t total = prog.totalBytes.load();
			const uint64_t done = prog.doneBytes.load();
			fraction = total ? static_cast<float>(static_cast<double>(done) / static_cast<double>(total)) : 0.0f;
			speed.Sample(prog.networkBytes.load());
			detail = FormatBytes(done) + " / " + FormatBytes(total) + "  ·  " + std::to_string(prog.doneFiles.load()) + " / "
				+ std::to_string(prog.totalFiles.load()) + " fichiers";
			if (phase == static_cast<int>(InstallPhase::Downloading) && speed.bytesPerSecond > 1.0)
			{
				const double remaining = total > done ? double(total - done) : 0.0;
				const int eta = static_cast<int>(remaining / speed.bytesPerSecond);
				detail += "  ·  " + FormatBytes(static_cast<uint64_t>(speed.bytesPerSecond)) + "/s  ·  "
					+ std::to_string(eta / 60) + " min " + std::to_string(eta % 60) + " s";
			}
		}
		else if (snap.state == LauncherState::UpdateAvailable)
		{
			fraction = 0.0f;
			detail = (snap.downloadIsMaximum ? "jusqu'à " : "") + FormatBytes(snap.downloadBytes) + " à télécharger, "
				+ FormatBytes(snap.installBytes) + " sur le disque";
			if (!snap.enoughDisk)
				detail += "  ·  " + std::string(kText.diskLow);
		}
		else if (snap.state == LauncherState::Ready)
		{
			fraction = 1.0f;
		}
		ImGui::ProgressBar(fraction, ImVec2(io.DisplaySize.x - buttonWidth - 48 * scale, 10 * scale), "");
		ImGui::TextDisabled("%s", detail.c_str());
		if (!playError.empty())
			ImGui::TextColored(Col(p.errorCol), "%s", playError.c_str());
		// « Jouer » reste actif pendant une maintenance (comptes de l'équipe) : simple avertissement.
		if (snap.maintenance && snap.maintenance->active && snap.gameInstalled
			&& (snap.state == LauncherState::Ready || snap.state == LauncherState::Offline))
		{
			const LocalTime end = ToLocalTime(snap.maintenance->end);
			char warn[256];
			std::snprintf(warn, sizeof(warn), kText.maintenancePlay, end.sameDayAsNow ? "à" : "au",
				end.sameDayAsNow ? end.hm.c_str() : (end.date + " " + end.hm).c_str());
			ImGui::TextColored(Col(p.warning), "%s", warn);
		}
		ImGui::EndGroup();

		ImGui::SetCursorPos(ImVec2(io.DisplaySize.x - buttonWidth - 16 * scale, barTop + 28 * scale));
		ImGui::PushStyleColor(ImGuiCol_Button, Col(p.primary));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Col(p.secondary));
		const ImVec2 bsize(buttonWidth, 52 * scale);
		switch (snap.state)
		{
		case LauncherState::Ready:
		case LauncherState::Offline:
			if (snap.gameInstalled && ImGui::Button(kText.play, bsize))
			{
				playError.clear();
				if (app.Play(playError) && snap.settings.closeOnPlay)
					PostMessageW(g_hwnd, WM_CLOSE, 0, 0);
			}
			else if (!snap.gameInstalled && ImGui::Button(kText.retry, bsize))
				app.Start(false);
			break;
		case LauncherState::UpdateAvailable:
			if (ImGui::Button(snap.gameInstalled ? kText.update : kText.install, bsize))
				app.RequestUpdate();
			break;
		case LauncherState::Updating:
		case LauncherState::Checking:
			if (ImGui::Button(kText.cancel, bsize))
			{
				app.Cancel();
				app.Start(false);
			}
			break;
		case LauncherState::Error:
			if (ImGui::Button(kText.retry, bsize))
				app.Start(false);
			break;
		default:
			ImGui::BeginDisabled();
			ImGui::Button(kText.wait, bsize);
			ImGui::EndDisabled();
			break;
		}
		ImGui::PopStyleColor(2);

		// --- Paramètres -------------------------------------------------------
		if (openSettings)
		{
			ImGui::OpenPopup(kText.settings);
			openSettings = false;
		}
		ImGui::SetNextWindowSize(ImVec2(520 * scale, 0));
		if (ImGui::BeginPopupModal(kText.settings, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
		{
			ImGui::TextDisabled("%s", kText.channel);
			int ch = editSettings.channel == "test" ? 1 : 0;
			ImGui::RadioButton(kText.channelLive, &ch, 0);
			ImGui::SameLine();
			ImGui::RadioButton(kText.channelTest, &ch, 1);
			editSettings.channel = ch == 1 ? "test" : "live";
			ImGui::Spacing();
			int limit = static_cast<int>(editSettings.limitMBps);
			ImGui::TextDisabled("%s", kText.limit);
			ImGui::SliderInt("##limit", &limit, 0, 100);
			editSettings.limitMBps = static_cast<uint32_t>(limit < 0 ? 0 : limit);
			ImGui::Checkbox(kText.closeOnPlay, &editSettings.closeOnPlay);
			ImGui::Separator();
			if (ImGui::Button(kText.repair))
			{
				app.ApplySettings(editSettings);
				app.Start(true);
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button(kText.closeDialog))
			{
				app.ApplySettings(editSettings);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
		ImGui::End();
	}

	/// Chemin complet de l'exécutable courant.
	std::wstring ExePath()
	{
		std::wstring buf(MAX_PATH, L'\0');
		while (true)
		{
			const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
			if (n < buf.size())
			{
				buf.resize(n);
				return buf;
			}
			buf.resize(buf.size() * 2);
		}
	}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
	bool selfUpdate = true;
	int argc = 0;
	if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc))
	{
		for (int i = 1; i < argc; ++i)
			if (std::wstring(argv[i]) == L"--no-self-update")
				selfUpdate = false;
		LocalFree(argv);
	}

	ImGui_ImplWin32_EnableDpiAwareness();
	const float dpi = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
	const float scale = dpi > 0.0f ? dpi : 1.0f;
	g_scale = scale;

	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.style = CS_CLASSDC;
	wc.lpfnWndProc = WndProc;
	wc.hInstance = instance;
	wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
	wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); // IDC_ARROW, indépendant de UNICODE
	wc.lpszClassName = L"LCDLLNLauncher";
	RegisterClassExW(&wc);
	const int w = static_cast<int>(kWidth * scale);
	const int h = static_cast<int>(kHeight * scale);
	const int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
	const int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
	g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"Les Chroniques de la Lune Noire",
		WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU, x, y, w, h, nullptr, nullptr, instance, nullptr);
	if (!g_hwnd || !CreateDevice(g_hwnd))
	{
		MessageBoxW(nullptr, L"Direct3D 11 est indisponible sur cette machine.", L"LCDLLN", MB_ICONERROR);
		CleanupDevice();
		return 1;
	}
	ShowWindow(g_hwnd, SW_SHOWDEFAULT);
	UpdateWindow(g_hwnd);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr; // aucun fichier imgui.ini à côté du jeu
	ImFontConfig cfg;
	cfg.OversampleH = 2;
	const char* segoe = "C:\\Windows\\Fonts\\segoeui.ttf";
	if (GetFileAttributesA(segoe) != INVALID_FILE_ATTRIBUTES)
	{
		// Latin-1 + Latin étendu A + ponctuation générale (« … », « — », apostrophe typographique
		// des titres de PR et des noms du lore) + symbole euro.
		static const ImWchar kRanges[] = { 0x0020, 0x00FF, 0x0100, 0x017F, 0x2000, 0x206F, 0x20AC, 0x20AC, 0 };
		io.Fonts->AddFontFromFileTTF(segoe, 17.0f * scale, &cfg, kRanges);
	}
	else
		io.Fonts->AddFontDefault();
	ApplyTheme();
	ImGui::GetStyle().ScaleAllSizes(scale);
	ImGui_ImplWin32_Init(g_hwnd);
	ImGui_ImplDX11_Init(g_device, g_context);

	{
		// Mise à l'échelle DPI : police chargée à la bonne taille, style ImGui mis à
		// l'échelle, et dimensions de mise en page multipliées par g_scale.
		LauncherApp app(std::filesystem::path(ExePath()), selfUpdate);
		app.Start(false);
		SpeedMeter speed;
		LauncherSettings edit;
		bool openSettings = false;
		std::string playError;
		bool running = true;
		const LnTheme::Palette& p = LnTheme::detail::kOrRoyal;
		const float clear[4] = { p.background.r, p.background.g, p.background.b, 1.0f };
		while (running)
		{
			MSG msg;
			while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&msg);
				DispatchMessageW(&msg);
				if (msg.message == WM_QUIT)
					running = false;
			}
			if (!running || app.ExitRequested())
				break;
			if (IsIconic(g_hwnd))
			{
				Sleep(50);
				continue;
			}
			ImGui_ImplDX11_NewFrame();
			ImGui_ImplWin32_NewFrame();
			ImGui::NewFrame();
			DrawFrame(app, speed, edit, openSettings, playError);
			ImGui::Render();
			g_context->OMSetRenderTargets(1, &g_target, nullptr);
			g_context->ClearRenderTargetView(g_target, clear);
			ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
			g_swapChain->Present(1, 0);
		}
		app.Cancel();
	}

	g_zoomImage.reset();
	g_newsTextures.Reset(); // avant la libération du périphérique D3D
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	CleanupDevice();
	DestroyWindow(g_hwnd);
	UnregisterClassW(wc.lpszClassName, wc.hInstance);
	return 0;
}
