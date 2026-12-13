#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <d3d12.h>
#include <wrl.h>
#include "MathUtility.h"

class DirectXCommon;
class TextureManager;

// 3Dモデル(形のデータ)。複数の Object3d から共有して使う
class Model
{
public:
	// directoryPath / filename: 読み込む .obj の場所(例: "resources", "plane.obj")
	void Initialize(DirectXCommon* dxCommon, TextureManager* textureManager,
		const std::string& directoryPath, const std::string& filename);
	// 描画(頂点・マテリアル・テクスチャを設定して、DrawCall)
	void Draw();

private:
	// 頂点データ(頂点1つ分)
	struct VertexData {
		Vector4 position;
		Vector2 texcoord;
		Vector3 normal;
	};

	// マテリアルデータ
	struct Material {
		Vector4 color;
		int32_t enableLighting;
		float padding[3];
		Matrix4x4 uvTransform;
	};

	// .mtlファイルから読むデータ
	struct MaterialData {
		std::string textureFilePath;
		uint32_t textureIndex = 0;	// TextureManager から受け取った番号
	};

	// .objファイルから読むデータ
	struct ModelData {
		std::vector<VertexData> vertices;
		MaterialData material;
	};

	// .mtlファイルの読み取り
	static MaterialData LoadMaterialTempFile(const std::string& directoryPath, const std::string& filename);
	// .objファイルの読み取り
	static ModelData LoadObjFile(const std::string& directoryPath, const std::string& filename);

	// 頂点データ作成
	void CreateVertexData();
	// マテリアルデータ作成
	void CreateMaterialData();

	// 借りているだけ(解放しない)
	DirectXCommon* dxCommon_ = nullptr;
	TextureManager* textureManager_ = nullptr;

	// objファイルのデータ
	ModelData modelData_;

	// バッファリソース
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_;
	// バッファリソース内のデータを指すポインタ
	VertexData* vertexData_ = nullptr;
	Material* materialData_ = nullptr;
	// バッファビュー
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
};