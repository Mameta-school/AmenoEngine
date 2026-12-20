#pragma once
#include <cstdint>
#include <d3d12.h>
#include "DirectXCommon.h"

class SrvManager
{
public:
	// SRVヒープの最大数
	static constexpr uint32_t kMaxSRVCount = 128;

	// reservedCount: 先頭から、この数だけは、他の用途で予約しておく
	void Initialize(DirectXCommon* dxCommon, uint32_t reservedCount);

	// 空いている番号を1つ確保して、その番号を返す
	uint32_t Allocate();

	// 番号から、ハンドルを取得する
	D3D12_CPU_DESCRIPTOR_HANDLE GetCPUDescriptorHandle(uint32_t index) const;
	D3D12_GPU_DESCRIPTOR_HANDLE GetGPUDescriptorHandle(uint32_t index) const;

	// SRV作成(テクスチャ用)
	void CreateSRVForTexture2D(uint32_t srvIndex, ID3D12Resource* resource, DXGI_FORMAT format, UINT mipLevels);
	// SRV作成(StructuredBuffer用)
	void CreateSRVForStructuredBuffer(uint32_t srvIndex, ID3D12Resource* resource, UINT numElements, UINT structureByteStride);

private:
	// 借りているだけ(解放しない)
	DirectXCommon* dxCommon_ = nullptr;
	// 次に確保する番号(これまでに使った数)
	uint32_t useIndex_ = 0;
};