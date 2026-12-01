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
//   gauche  : onglets « Actualités » (portail) et « Mises à jour » (journal des versions) ;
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

	/// Onglet « Actualités » : annonces du portail (titre, date, texte, lien facultatif).
	void DrawPortalNews(const std::vector<PortalNews>& news, const LnTheme::Palette& p)
	{
		int id = 0;
		for (const PortalNews& n : news)
		{
			ImGui::PushID(id++);
			ImGui::TextDisabled("%s", n.date.c_str());
			ImGui::PushTextWrapPos(0.0f);
			ImGui::TextColored(Col(p.accent), "%s", n.title.c_str());
			ImGui::TextUnformatted(n.text.c_str());
			ImGui::PopTextWrapPos();
			if (!n.link.empty() && ImGui::SmallButton(kText.readMore))
				OpenHttpsLink(n.link);
			ImGui::Spacing();
			ImGui::PopID();
		}
	}

	/// Dessine une image complète du launcher.
	void DrawFrame(LauncherApp& app, SpeedMeter& speed, LauncherSettings& editSettings, bool& openSettings, std::string& playError)
	{
		const LnTheme::Palette& p = LnTheme::detail::kOrRoyal;
		const LauncherSnapshot snap = app.Snapshot();
		const InstallProgress& prog = app.Progress();
		ImGuiIO& io = ImGui::GetIO();
		const float scale = g_scale;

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
					DrawPortalNews(snap.portalNews, p);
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
			const ImVec2 pos = ImGui::GetCursorScreenPos();
			const float r = 5 * scale;
			ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(pos.x + r, pos.y + ImGui::GetTextLineHeight() * 0.5f), r,
				ImGui::GetColorU32(dot));
			ImGui::Dummy(ImVec2(r * 2 + 6 * scale, ImGui::GetTextLineHeight()));
			ImGui::SameLine();
			ImGui::Text("%s", label);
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

	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	CleanupDevice();
	DestroyWindow(g_hwnd);
	UnregisterClassW(wc.lpszClassName, wc.hInstance);
	return 0;
}
