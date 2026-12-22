#include "Overlay.h"

#include "Controller.h"
#include "CrashLog.h"
#include "HUD.h"

#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>

#include <MinHook.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>

namespace Chaos::Overlay
{
	namespace
	{
		using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
		constexpr std::size_t kPresentIndex = 8;  // IDXGISwapChain vtable slot

		PresentFn            g_originalPresent{ nullptr };
		HWND                 g_gameWindow{ nullptr };
		ID3D11Device*        g_device{ nullptr };
		ID3D11DeviceContext* g_context{ nullptr };
		bool                 g_initialized{ false };
		bool                 g_failed{ false };
		HUD                  g_hud;

		std::optional<std::chrono::steady_clock::time_point> g_lastFrame;

		bool InitImGui(IDXGISwapChain* a_swapChain)
		{
			if (FAILED(a_swapChain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&g_device))) || !g_device) {
				logger::error("Overlay: could not get the D3D11 device from the swap chain");
				return false;
			}
			g_device->GetImmediateContext(&g_context);

			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			auto& io = ImGui::GetIO();
			io.IniFilename = nullptr;
			io.LogFilename = nullptr;
			io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
			io.MouseDrawCursor = false;

			g_hud.LoadFonts();

			if (!ImGui_ImplDX11_Init(g_device, g_context)) {
				logger::error("Overlay: ImGui DX11 backend failed to initialize");
				return false;
			}
			logger::info("Overlay: ImGui {} initialized", IMGUI_VERSION);
			return true;
		}

		bool IsGameSwapChain(IDXGISwapChain* a_swapChain, DXGI_SWAP_CHAIN_DESC& a_desc)
		{
			if (FAILED(a_swapChain->GetDesc(&a_desc))) {
				return false;
			}
			if (!g_gameWindow) {
				g_gameWindow = a_desc.OutputWindow;  // fallback: lock onto the first swap chain we see
			}
			return a_desc.OutputWindow == g_gameWindow;
		}

		void RenderFrame(IDXGISwapChain* a_swapChain)
		{
			DXGI_SWAP_CHAIN_DESC desc{};
			if (!IsGameSwapChain(a_swapChain, desc)) {
				return;
			}
			// The whole mod runs from here. Without a HUD, effects must still end and hotkeys must still work.
			const auto controller = Controller::GetSingleton();
			controller->SetGameWindow(g_gameWindow);
			controller->RequestUpdate();
			if (g_failed) {
				return;
			}
			if (!g_initialized) {
				if (!InitImGui(a_swapChain)) {
					g_failed = true;
					return;
				}
				g_initialized = true;
			}

			const auto snapshot = controller->GetSnapshot();

			const auto now = std::chrono::steady_clock::now();
			const float delta = g_lastFrame ? std::chrono::duration<float>(now - *g_lastFrame).count() : 1.0f / 60.0f;
			g_lastFrame = now;

			if (!snapshot.DrawGameFrame()) {
				g_hud.Hide();
				return;
			}

			const auto width = static_cast<float>(desc.BufferDesc.Width);
			const auto height = static_cast<float>(desc.BufferDesc.Height);
			if (width < 1.0f || height < 1.0f) {
				return;
			}

			auto& io = ImGui::GetIO();
			io.DisplaySize = { width, height };
			io.DeltaTime = std::clamp(delta, 1.0f / 1000.0f, 0.25f);

			ImGui_ImplDX11_NewFrame();
			ImGui::NewFrame();
			g_hud.Draw(ImGui::GetForegroundDrawList(), snapshot, width, height, io.DeltaTime);
			ImGui::Render();

			ID3D11Texture2D* backBuffer = nullptr;
			if (FAILED(a_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backBuffer))) || !backBuffer) {
				return;
			}

			ID3D11RenderTargetView* renderTarget = nullptr;
			HRESULT                  hr = g_device->CreateRenderTargetView(backBuffer, nullptr, &renderTarget);
			if (FAILED(hr)) {
				// typeless back buffers need an explicit view format
				D3D11_RENDER_TARGET_VIEW_DESC viewDesc{};
				viewDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
				viewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
				hr = g_device->CreateRenderTargetView(backBuffer, &viewDesc, &renderTarget);
			}
			backBuffer->Release();
			if (FAILED(hr) || !renderTarget) {
				return;
			}

			// keep the game's (or ENB's/ReShade's) render targets intact
			ID3D11RenderTargetView* previousTargets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
			ID3D11DepthStencilView* previousDepth = nullptr;
			g_context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, previousTargets, &previousDepth);

			g_context->OMSetRenderTargets(1, &renderTarget, nullptr);
			ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

			g_context->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, previousTargets, previousDepth);
			for (auto* target : previousTargets) {
				if (target) {
					target->Release();
				}
			}
			if (previousDepth) {
				previousDepth->Release();
			}
			renderTarget->Release();
		}

		HRESULT STDMETHODCALLTYPE HookedPresent(IDXGISwapChain* a_swapChain, UINT a_syncInterval, UINT a_flags)
		{
			try {
				const CrashLog::Scope step("Drawing HUD");
				RenderFrame(a_swapChain);
			} catch (const std::exception& e) {
				logger::error("Overlay: {}, HUD disabled", e.what());
				g_failed = true;
			} catch (...) {
				logger::error("Overlay: unknown exception, HUD disabled");
				g_failed = true;
			}
			return g_originalPresent(a_swapChain, a_syncInterval, a_flags);
		}

		// Fallback if the renderer's swap chain is not available: read Present from a throwaway swap chain.
		void* PresentFromDummySwapChain()
		{
			WNDCLASSEXW windowClass{ sizeof(WNDCLASSEXW) };
			windowClass.lpfnWndProc = DefWindowProcW;
			windowClass.hInstance = GetModuleHandleW(nullptr);
			windowClass.lpszClassName = L"TotallySkyrimChaosDummy";
			RegisterClassExW(&windowClass);
			const HWND window = CreateWindowW(windowClass.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr, nullptr, windowClass.hInstance, nullptr);

			DXGI_SWAP_CHAIN_DESC desc{};
			desc.BufferCount = 1;
			desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
			desc.OutputWindow = window;
			desc.SampleDesc.Count = 1;
			desc.Windowed = TRUE;
			desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

			IDXGISwapChain*      swapChain = nullptr;
			ID3D11Device*        device = nullptr;
			ID3D11DeviceContext* context = nullptr;
			void*                present = nullptr;
			if (SUCCEEDED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
					&desc, &swapChain, &device, nullptr, &context))) {
				present = (*reinterpret_cast<void***>(swapChain))[kPresentIndex];
				swapChain->Release();
				device->Release();
				context->Release();
			}
			DestroyWindow(window);
			UnregisterClassW(windowClass.lpszClassName, windowClass.hInstance);
			return present;
		}
	}

	bool Install()
	{
		void* target = nullptr;

		const auto renderer = RE::BSGraphics::Renderer::GetSingleton();
		if (renderer) {
			const auto& window = renderer->GetRuntimeData().renderWindows[0];
			if (window.swapChain) {
				auto* swapChain = reinterpret_cast<IDXGISwapChain*>(window.swapChain);
				target = (*reinterpret_cast<void***>(swapChain))[kPresentIndex];
				g_gameWindow = reinterpret_cast<HWND>(window.hWnd);
				logger::info("Overlay: using the game's swap chain");
			}
		}
		if (!target) {
			logger::warn("Overlay: game swap chain not found, using a dummy swap chain");
			target = PresentFromDummySwapChain();
		}
		if (!target) {
			logger::error("Overlay: could not find IDXGISwapChain::Present, HUD disabled");
			return false;
		}

		if (const auto status = MH_Initialize(); status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED) {
			logger::error("Overlay: MinHook init failed ({})", MH_StatusToString(status));
			return false;
		}
		if (const auto status = MH_CreateHook(target, reinterpret_cast<void*>(&HookedPresent), reinterpret_cast<void**>(&g_originalPresent)); status != MH_OK) {
			logger::error("Overlay: could not hook Present ({})", MH_StatusToString(status));
			return false;
		}
		if (const auto status = MH_EnableHook(target); status != MH_OK) {
			logger::error("Overlay: could not enable Present hook ({})", MH_StatusToString(status));
			return false;
		}
		logger::info("Overlay: Present hooked");
		return true;
	}
}
