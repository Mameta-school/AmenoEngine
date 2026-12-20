#include "TextureManager.h"
#include "SrvManager.h"
#include <cassert>

void TextureManager::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager) {
	assert(dxCommon);
	assert(srvManager);
	dxCommon_ = dxCommon;
	srvManager_ = srvManager;

	// 最大数ぶんの場所をあらかじめ確保しておく
	textures_.reserve(kMaxTextures);
}

uint32_t TextureManager::Load(const std::string& filePath) {
	// 読み込み済みなら、その番号を返す(同じ画像を2回読まない)
	std::unordered_map<std::string, uint32_t>::iterator it = pathToIndex_.find(filePath);
	if (it != pathToIndex_.end()) {
		return it->second;
	}

	// 最大数を超えないようにする
	assert(textures_.size() < kMaxTextures);

	ID3D12Device* device = dxCommon_->GetDevice();

	// 画像を読み込んで、ミップマップ付きのデータにする
	DirectX::ScratchImage mipImages = LoadTexture(filePath);

	TextureData data;
	data.filePath = filePath;
	data.metadata = mipImages.GetMetadata();

	// テクスチャのリソースを作って、画像データを転送する
	data.resource = CreateTextureResource(device, data.metadata);
	Microsoft::WRL::ComPtr<ID3D12Resource> intermediate =
		UploadTextureData(data.resource.Get(), mipImages, device, dxCommon_->GetCommandList());

	// SRVヒープの空き番号を、SrvManager からもらって、SRVを作る
	data.srvIndex = srvManager_->Allocate();
	srvManager_->CreateSRVForTexture2D(
		data.srvIndex, data.resource.Get(), data.metadata.format, UINT(data.metadata.mipLevels));

	// 転送コマンドを実行して、終わるまで待つ(その後は中間リソースを捨ててよい)
	dxCommon_->ExecuteCommandsAndWait();

	// 登録する
	uint32_t textureIndex = static_cast<uint32_t>(textures_.size());
	textures_.push_back(data);
	pathToIndex_[filePath] = textureIndex;
	return textureIndex;
}

D3D12_GPU_DESCRIPTOR_HANDLE TextureManager::GetSrvHandleGPU(uint32_t textureIndex) const {
	assert(textureIndex < textures_.size());
	// SRVの番号から、ハンドルを SrvManager に聞く
	return srvManager_->GetGPUDescriptorHandle(textures_[textureIndex].srvIndex);
}

const DirectX::TexMetadata& TextureManager::GetMetaData(uint32_t textureIndex) const {
	assert(textureIndex < textures_.size());
	return textures_[textureIndex].metadata;
}