#include "TextureManager.h"
#include <cassert>

void TextureManager::Initialize(DirectXCommon* dxCommon, uint32_t startSrvIndex) {
	assert(dxCommon);
	dxCommon_ = dxCommon;
	startSrvIndex_ = startSrvIndex;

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

	// このテクスチャが使うSRVの番号(開始番号 + テクスチャ番号)
	uint32_t textureIndex = static_cast<uint32_t>(textures_.size());
	uint32_t srvIndex = startSrvIndex_ + textureIndex;

	// SRVを作る
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = data.metadata.format;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = UINT(data.metadata.mipLevels);
	device->CreateShaderResourceView(data.resource.Get(), &srvDesc, dxCommon_->GetSrvCPUHandle(srvIndex));
	data.srvHandleGPU = dxCommon_->GetSrvGPUHandle(srvIndex);

	// 転送コマンドを実行して、終わるまで待つ(その後は中間リソースを捨ててよい)
	dxCommon_->ExecuteCommandsAndWait();

	// 登録する
	textures_.push_back(data);
	pathToIndex_[filePath] = textureIndex;
	return textureIndex;
}

D3D12_GPU_DESCRIPTOR_HANDLE TextureManager::GetSrvHandleGPU(uint32_t textureIndex) const {
	assert(textureIndex < textures_.size());
	return textures_[textureIndex].srvHandleGPU;
}

const DirectX::TexMetadata& TextureManager::GetMetaData(uint32_t textureIndex) const {
	assert(textureIndex < textures_.size());
	return textures_[textureIndex].metadata;
}