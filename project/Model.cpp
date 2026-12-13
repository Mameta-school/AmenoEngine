#include "Model.h"
#include "DirectXCommon.h"
#include "TextureManager.h"
#include "ResourceUtility.h"
#include "GraphicsPipeline.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <sstream>

void Model::Initialize(DirectXCommon* dxCommon, TextureManager* textureManager,
	const std::string& directoryPath, const std::string& filename) {
	assert(dxCommon);
	assert(textureManager);
	// 引数で受け取ってメンバ変数に記録する
	dxCommon_ = dxCommon;
	textureManager_ = textureManager;

	// モデル読み込み
	modelData_ = LoadObjFile(directoryPath, filename);

	// .mtl にテクスチャの指定がなければ、uvChecker を使う
	if (modelData_.material.textureFilePath.empty()) {
		modelData_.material.textureFilePath = "resources/uvChecker.png";
	}
	// .obj が参照しているテクスチャを読み込んで、番号を覚えておく
	modelData_.material.textureIndex = textureManager_->Load(modelData_.material.textureFilePath);

	CreateVertexData();
	CreateMaterialData();
}

void Model::Draw() {
	ID3D12GraphicsCommandList* commandList = dxCommon_->GetCommandList();

	// VertexBufferViewを設定
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView_);
	// マテリアルCBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(kRootParamMaterial, materialResource_->GetGPUVirtualAddress());
	// SRVのDescriptorTableの先頭を設定(番号からハンドルを得る)
	commandList->SetGraphicsRootDescriptorTable(
		kRootParamTexture,
		textureManager_->GetSrvHandleGPU(modelData_.material.textureIndex));

	// 描画!(DrawCall/ドローコール)
	commandList->DrawInstanced(UINT(modelData_.vertices.size()), 1, 0, 0);
}

void Model::CreateVertexData() {
	ID3D12Device* device = dxCommon_->GetDevice();

	size_t sizeInBytes = sizeof(VertexData) * modelData_.vertices.size();
	assert(sizeInBytes > 0);

	vertexResource_ = CreateBufferResource(device, sizeInBytes);

	// VertexBufferView を作成する
	vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
	vertexBufferView_.SizeInBytes = UINT(sizeInBytes);
	vertexBufferView_.StrideInBytes = sizeof(VertexData);

	// 書き込むためのアドレスを取得して、頂点データをコピーする
	vertexResource_->Map(0, nullptr, reinterpret_cast<void**>(&vertexData_));
	std::memcpy(vertexData_, modelData_.vertices.data(), sizeInBytes);
}

void Model::CreateMaterialData() {
	ID3D12Device* device = dxCommon_->GetDevice();

	// マテリアルリソースを作る
	materialResource_ = CreateBufferResource(device, sizeof(Material));
	// 書き込むためのアドレスを取得して、materialData_ に割り当てる
	materialResource_->Map(0, nullptr, reinterpret_cast<void**>(&materialData_));

	// マテリアルデータの初期値を書き込む
	materialData_->color = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
	// まずは光なしで、見えることを確認する(光を効かせるなら 1:Lambert、2:HalfLambert)
	materialData_->enableLighting = 0;
	materialData_->uvTransform = MathUtility::MakeIdentity4x4();
}

Model::MaterialData Model::LoadMaterialTempFile(const std::string& directoryPath, const std::string& filename) {
	// 中で必要となる変数の宣言
	MaterialData materialData;
	std::string line;
	// ファイルを開く
	std::ifstream file(directoryPath + "/" + filename);
	assert(file.is_open());
	// 実際にファイルを読み、MaterialDataを構築していく
	while (std::getline(file, line)) {
		std::string identifier;
		std::istringstream s(line);
		s >> identifier;

		if (identifier == "map_Kd") {
			std::string textureFilename;
			s >> textureFilename;
			// 連続してファイルパスにする
			materialData.textureFilePath = directoryPath + "/" + textureFilename;
		}
	}
	return materialData;
}

Model::ModelData Model::LoadObjFile(const std::string& directoryPath, const std::string& filename) {
	// 中で必要となる変数の宣言
	ModelData modelData;
	std::vector<Vector4> positions;
	std::vector<Vector3> normals;
	std::vector<Vector2> texcoords;
	std::string line;
	// ファイルを開く
	std::ifstream file(directoryPath + "/" + filename);
	assert(file.is_open());
	// 実際にファイルを読み、ModelDataを構築していく
	while (std::getline(file, line)) {
		std::string identifier;
		std::istringstream s(line);
		s >> identifier;

		if (identifier == "v") {
			Vector4 position;
			s >> position.x >> position.y >> position.z;
			position.w = 1.0f;
			positions.push_back(position);
		}
		else if (identifier == "vt") {
			Vector2 texcoord;
			s >> texcoord.x >> texcoord.y;
			texcoords.push_back(texcoord);
		}
		else if (identifier == "vn") {
			Vector3 normal;
			s >> normal.x >> normal.y >> normal.z;
			normals.push_back(normal);
		}
		else if (identifier == "f") {
			VertexData triangle[3];
			// 面は三角形限定
			for (int32_t faceVertex = 0; faceVertex < 3; ++faceVertex) {
				std::string vertexDefinition;
				s >> vertexDefinition;
				// 「位置/UV/法線」を分解してIndexを取得する
				std::istringstream v(vertexDefinition);
				uint32_t elementIndices[3];
				for (int32_t element = 0; element < 3; ++element) {
					std::string index;
					std::getline(v, index, '/');
					elementIndices[element] = std::stoi(index);
				}
				// 要素へのIndexから、実際の値を取得して、頂点を構築する
				Vector4 position = positions[elementIndices[0] - 1];
				Vector2 texcoord = texcoords[elementIndices[1] - 1];
				Vector3 normal = normals[elementIndices[2] - 1];
				position.x *= -1.0f;
				normal.x *= -1.0f;
				texcoord.y = 1.0f - texcoord.y;
				triangle[faceVertex] = { position, texcoord, normal };
			}
			// 頂点を逆順で登録して、回り順を逆にする
			modelData.vertices.push_back(triangle[2]);
			modelData.vertices.push_back(triangle[1]);
			modelData.vertices.push_back(triangle[0]);
		}
		else if (identifier == "mtllib") {
			// .mtlファイルの名前を取得して、読み込む
			std::string materialFilename;
			s >> materialFilename;
			modelData.material = LoadMaterialTempFile(directoryPath, materialFilename);
		}
	}
	return modelData;
}