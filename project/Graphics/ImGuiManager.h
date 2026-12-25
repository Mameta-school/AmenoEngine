#pragma once
#include <d3d12.h>
#include "WinApp.h"
#include "DirectXCommon.h"

class SrvManager;

class ImGuiManager {
public:
	void Initialize(WinApp* winApp, DirectXCommon* dxCommon, SrvManager* srvManager);
	void Finalize();
	// フレーム開始(ImGui::NewFrame)。ImGuiのウィジェットを書く前に呼ぶ
	void Begin();
	// フレーム終了(ImGui::Render)。ウィジェットを書き終わったら呼ぶ
	void End();
	// 描画コマンドを積む。DirectXCommon::PostDraw の前に呼ぶ
	void Draw(ID3D12GraphicsCommandList* commandList);
};
