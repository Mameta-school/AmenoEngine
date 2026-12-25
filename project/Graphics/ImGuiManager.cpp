#include "ImGuiManager.h"
#include "WinApp.h"
#include "DirectXCommon.h"
#include "SrvManager.h"

#ifdef USE_IMGUI
#include "imgui.h"
#include "imgui_impl_dx12.h"
#include "imgui_impl_win32.h"
#endif

void ImGuiManager::Initialize([[maybe_unused]] WinApp* winApp, [[maybe_unused]] DirectXCommon* dxCommon, [[maybe_unused]] SrvManager* srvManager) {
#ifdef USE_IMGUI
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::StyleColorsDark();
	ImGui_ImplWin32_Init(winApp->GetHwnd());

	// 初期化に必要な情報を、まとめて構造体に入れる(新しいImGuiの書き方)
	ImGui_ImplDX12_InitInfo initInfo = {};
	initInfo.Device = dxCommon->GetDevice();
	initInfo.CommandQueue = dxCommon->GetCommandQueue();
	initInfo.NumFramesInFlight = DirectXCommon::kBackBufferCount;
	initInfo.RTVFormat = DirectXCommon::kRtvFormat;
	initInfo.SrvDescriptorHeap = dxCommon->GetSrvDescriptorHeap();
	// ImGuiが使うSRVの番号も、テクスチャと同じく SrvManager から確保する(SRVヒープを共有する)
	uint32_t srvIndex = srvManager->Allocate();
	initInfo.LegacySingleSrvCpuDescriptor = srvManager->GetCPUDescriptorHandle(srvIndex);
	initInfo.LegacySingleSrvGpuDescriptor = srvManager->GetGPUDescriptorHandle(srvIndex);
	ImGui_ImplDX12_Init(&initInfo);
#endif
}

void ImGuiManager::Finalize() {
#ifdef USE_IMGUI
	// 初期化と逆順に行う
	ImGui_ImplDX12_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
#endif
}

void ImGuiManager::Begin() {
#ifdef USE_IMGUI
	ImGui_ImplDX12_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
#endif
}

void ImGuiManager::End() {
#ifdef USE_IMGUI
	// ImGuiの内部コマンドを生成する
	ImGui::Render();
#endif
}

void ImGuiManager::Draw([[maybe_unused]] ID3D12GraphicsCommandList* commandList) {
#ifdef USE_IMGUI
	ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), commandList);
#endif
}