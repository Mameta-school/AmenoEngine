#include "Object3d.h"
#include "Object3dCommon.h"
#include "ResourceUtility.h"
#include "GraphicsPipeline.h"
#include "TextureManager.h"
#include "WinApp.h"
#include <fstream>
#include <sstream>

void Object3d::Initialize(Object3dCommon* object3dCommon, TextureManager* textureManager) {
	assert(object3dCommon);
	assert(textureManager);
	// 引数で受け取ってメンバ変数に記録する
	this->object3dCommon_ = object3dCommon;
	this->textureManager_ = textureManager;
	// モデル読み込み
	modelData_ = LoadObjFile("resources", "plane.obj");
	// テクスチャを読み込んで、番号を覚える
	modelData_.material.textureIndex = textureManager_->Load(modelData_.material.textureFilePath);

	// Transform変数を作る
	transform_ = { {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f} };
	cameraTransform_ = { {1.0f, 1.0f, 1.0f}, {0.3f, 0.0f, 0.0f}, {0.0f, 4.0f, -10.0f} };

	CreateVertexData();
	CreateMaterialData();
	CreateTransformationMatrixData();
	CreateDirectionalLightData();
}
Object3d::MaterialData Object3d::LoadMaterialTempFile(const std::string& directoryPath, const std::string& filename) {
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

		// identifierに応じた処理
		if (identifier == "map_Kd") {
			std::string textureFilename;
			s >> textureFilename;
			// 連続してファイルパスにする
			materialData.textureFilePath = directoryPath + "/" + textureFilename;
		}
	}
	return materialData;
}

Object3d::ModelData Object3d::LoadObjFile(const std::string& directoryPath, const std::string& filename) {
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

void Object3d::CreateVertexData() {
	ID3D12Device* device = object3dCommon_->GetDxCommon()->GetDevice();

	vertexResource_ = CreateBufferResource(device, sizeof(VertexData) * 4);
	
	// VertexBufferView を作成する
	vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
	vertexBufferView_.SizeInBytes = sizeof(VertexData) * 4;
	vertexBufferView_.StrideInBytes = sizeof(VertexData);

	// 書き込むためのアドレスを取得して、vertexData_に割り当てる
	vertexResource_->Map(0, nullptr, reinterpret_cast<void**>(&vertexData_));
}

void Object3d::CreateMaterialData() {
	ID3D12Device* device = object3dCommon_->GetDxCommon()->GetDevice();

	// マテリアルリソースを作る
	materialResource_ = CreateBufferResource(device, sizeof(Material));
	// 書き込むためのアドレスを取得して、materialData_ に割り当てる
	materialResource_->Map(0, nullptr, reinterpret_cast<void**>(&materialData_));

	// マテリアルデータの初期値を書き込む
	materialData_->color = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
	materialData_->enableLighting = false;
	materialData_->uvTransform = MathUtility::MakeIdentity4x4();
}

void Object3d::CreateTransformationMatrixData() {
	ID3D12Device* device = object3dCommon_->GetDxCommon()->GetDevice();

	// 座標変換行列リソースを作る
	transformationMatrixResource_ = CreateBufferResource(device, sizeof(TransformationMatrix));
	// 書き込むためのアドレスを取得して、transformationMatrixData_ に割り当てる
	transformationMatrixResource_->Map(0, nullptr, reinterpret_cast<void**>(&transformationMatrixData_));

	// 単位行列を書きこんでおく
	transformationMatrixData_->WVP = MathUtility::MakeIdentity4x4();
	transformationMatrixData_->World = MathUtility::MakeIdentity4x4();
}

void Object3d::CreateDirectionalLightData() {
	ID3D12Device* device = object3dCommon_->GetDxCommon()->GetDevice();

	// 平行光源リソースを作る
	directionalLightResource_ = CreateBufferResource(device, sizeof(DirectionalLight));
	// 平行光源リソースにデータを書き込むためのアドレスを取得して平行光源構造体のポインタに割り当てる
	directionalLightResource_->Map(0, nullptr, reinterpret_cast<void**>(&directionalLightData_));

	// デフォルト値を書き込んでおく
	directionalLightData_->color = { 1.0f, 1.0f, 1.0f, 1.0f };
	directionalLightData_->direction = { 0.0f, -1.0f, 1.0f };
	directionalLightData_->intensity = 1.0f;
}

void Object3d::Update() {
	// TransformからWorldMatrixを作る
	Matrix4x4 worldMatrix = MathUtility::MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);

	// cameraTransformからcameraMatrixを作る
	Matrix4x4 cameraMatrix = MathUtility::MakeAffineMatrix(cameraTransform_.scale, cameraTransform_.rotate, cameraTransform_.translate);

	// cameraMatrixからviewMatrixを作る
	Matrix4x4 viewMatrix = MathUtility::Inverse(cameraMatrix);

	// ProjectionMatrixを作って透視投影行列を書き込む
	float aspectRatio = float(WinApp::kClientWidth) / float(WinApp::kClientHeight);
	Matrix4x4 projectionMatrix = MathUtility::MakePerspectiveFovMatrix(0.45f, aspectRatio, 0.1f, 100.0f);

	// 3つを掛け合わせて、バッファに書き込む
	transformationMatrixData_->WVP = MathUtility::Multiply(worldMatrix, MathUtility::Multiply(viewMatrix, projectionMatrix));
	transformationMatrixData_->World = worldMatrix;
}

void Object3d::Draw() {
	// コマンドリストは、DirectXCommon から借りる
	ID3D12GraphicsCommandList* commandList = object3dCommon_->GetDxCommon()->GetCommandList();

	// VertexBufferViewを設定
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView_);

	// マテリアルCBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(kRootParamMaterial, materialResource_->GetGPUVirtualAddress());
	// 座標変換行列CBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(kRootParamTransformation, transformationMatrixResource_->GetGPUVirtualAddress());
	// SRVのDescriptorTableの先頭を設定
	commandList->SetGraphicsRootDescriptorTable(
		kRootParamTexture,
		textureManager_->GetSrvHandleGPU(modelData_.material.textureIndex));
	// 平行光源CBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(kRootParamDirectionalLight, directionalLightResource_->GetGPUVirtualAddress());

	// 描画!(DrawCall/ドローコール)
	commandList->DrawInstanced(UINT(modelData_.vertices.size()), 1, 0, 0);
}