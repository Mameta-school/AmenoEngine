#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <wrl.h>
#include <d3d12.h>
#include "DirectXCommon.h"
#include "ResourceUtility.h"

class SrvManager;

// テクスチャを1か所で読み込んで管理するクラス
// スプライトも3Dモデルも、ここから番号でテクスチャを借りて使う
class TextureManager {
public:
	// 管理できるテクスチャの最大数
	static constexpr uint32_t kMaxTextures = 64;

	// SRVの番号は、SrvManager が確保するので、ここでは決めない
	void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager);

	// 画像を読み込んで、テクスチャ番号を返す
	uint32_t Load(const std::string& filePath);

	// テクスチャ番号から、シェーダーに渡すためのSRVハンドルを取得する
	D3D12_GPU_DESCRIPTOR_HANDLE GetSrvHandleGPU(uint32_t textureIndex) const;
	// テクスチャ番号から、画像のサイズなどの情報を取得する
	const DirectX::TexMetadata& GetMetaData(uint32_t textureIndex) const;

private:
	// テクスチャ1枚分のデータ
	struct TextureData {
		std::string filePath;
		DirectX::TexMetadata metadata;
		Microsoft::WRL::ComPtr<ID3D12Resource> resource;
		// SrvManager から確保した、SRVヒープの番号
		uint32_t srvIndex = 0;
	};

	// 借りているだけ(解放しない)
	DirectXCommon* dxCommon_ = nullptr;
	SrvManager* srvManager_ = nullptr;
	// 読み込んだテクスチャ(配列の添字がテクスチャ番号)
	std::vector<TextureData> textures_;
	// 画像のパス → テクスチャ番号(同じ画像を2回読まないための索引)
	std::unordered_map<std::string, uint32_t> pathToIndex_;
};