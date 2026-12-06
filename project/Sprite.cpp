#include "Sprite.h"
#include "SpriteCommon.h"
#include "TextureManager.h"
#include "ResourceUtility.h"
#include "GraphicsPipeline.h"
#include "WinApp.h"
#include <cassert>

void Sprite::Initialize(SpriteCommon* spriteCommon, TextureManager* textureManager, uint32_t textureIndex) {
	assert(spriteCommon);
	assert(textureManager);
	this->spriteCommon_ = spriteCommon;
	this->textureManager_ = textureManager;
	this->textureIndex_ = textureIndex;

	CreateVertexData();
	CreateMaterialData();
	CreateTransformationMatrixData();
}

void Sprite::CreateVertexData() {
	ID3D12Device* device = spriteCommon_->GetDxCommon()->GetDevice();

	vertexResource_ = CreateBufferResource(device, sizeof(VertexData) * 4);
	indexResource_ = CreateBufferResource(device, sizeof(uint32_t) * 6);

	// VertexBufferView を作成する(値を設定するだけ)
	vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
	vertexBufferView_.SizeInBytes = sizeof(VertexData) * 4;
	vertexBufferView_.StrideInBytes = sizeof(VertexData);

	// IndexBufferView を作成する(値を設定するだけ)
	indexBufferView_.BufferLocation = indexResource_->GetGPUVirtualAddress();
	indexBufferView_.SizeInBytes = sizeof(uint32_t) * 6;
	indexBufferView_.Format = DXGI_FORMAT_R32_UINT;

	// 書き込むためのアドレスを取得して、vertexData_ / indexData_ に割り当てる
	vertexResource_->Map(0, nullptr, reinterpret_cast<void**>(&vertexData_));
	indexResource_->Map(0, nullptr, reinterpret_cast<void**>(&indexData_));
}

void Sprite::CreateMaterialData() {
	ID3D12Device* device = spriteCommon_->GetDxCommon()->GetDevice();

	// マテリアルリソースを作る
	materialResource_ = CreateBufferResource(device, sizeof(Material));
	// 書き込むためのアドレスを取得して、materialData_ に割り当てる
	materialResource_->Map(0, nullptr, reinterpret_cast<void**>(&materialData_));

	// マテリアルデータの初期値を書き込む
	materialData_->color = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
	materialData_->enableLighting = false;
	materialData_->uvTransform = MathUtility::MakeIdentity4x4();
}

void Sprite::CreateTransformationMatrixData() {
	ID3D12Device* device = spriteCommon_->GetDxCommon()->GetDevice();

	// 座標変換行列リソースを作る
	transformationMatrixResource_ = CreateBufferResource(device, sizeof(TransformationMatrix));
	// 書き込むためのアドレスを取得して、transformationMatrixData_ に割り当てる
	transformationMatrixResource_->Map(0, nullptr, reinterpret_cast<void**>(&transformationMatrixData_));

	// 単位行列を書きこんでおく
	transformationMatrixData_->WVP = MathUtility::MakeIdentity4x4();
	transformationMatrixData_->World = MathUtility::MakeIdentity4x4();
}

void Sprite::Update() {
	// ---------- 表示サイズを頂点に反映する ----------
	// 左上を原点(0,0)として、右下が size_ になる四角形
	vertexData_[0].position = { 0.0f, size_.y, 0.0f, 1.0f };	// 左下
	vertexData_[0].texcoord = { 0.0f, 1.0f };
	vertexData_[0].normal = { 0.0f, 0.0f, -1.0f };
	vertexData_[1].position = { 0.0f, 0.0f, 0.0f, 1.0f };		// 左上
	vertexData_[1].texcoord = { 0.0f, 0.0f };
	vertexData_[1].normal = { 0.0f, 0.0f, -1.0f };
	vertexData_[2].position = { size_.x, size_.y, 0.0f, 1.0f };	// 右下
	vertexData_[2].texcoord = { 1.0f, 1.0f };
	vertexData_[2].normal = { 0.0f, 0.0f, -1.0f };
	vertexData_[3].position = { size_.x, 0.0f, 0.0f, 1.0f };	// 右上
	vertexData_[3].texcoord = { 1.0f, 0.0f };
	vertexData_[3].normal = { 0.0f, 0.0f, -1.0f };

	// インデックスリソースにデータを書き込む
	indexData_[0] = 0;
	indexData_[1] = 1;
	indexData_[2] = 2;
	indexData_[3] = 1;
	indexData_[4] = 3;
	indexData_[5] = 2;

	// ---------- 座標・回転角を行列に反映する ----------
	// Transform情報を作る(座標と回転角はメンバ変数から)
	Transform transform;
	transform.scale = { 1.0f, 1.0f, 1.0f };
	transform.rotate = { 0.0f, 0.0f, rotation_ };
	transform.translate = { position_.x, position_.y, 0.0f };

	// TransformからWorldMatrixを作る
	Matrix4x4 worldMatrix = MathUtility::MakeAffineMatrix(transform.scale, transform.rotate, transform.translate);
	// ViewMatrixを作って単位行列を代入
	Matrix4x4 viewMatrix = MathUtility::MakeIdentity4x4();
	// ProjectionMatrixを作って並行投影行列を書き込む
	Matrix4x4 projectionMatrix = MathUtility::MakeOrthographicMatrix(
		0.0f, 0.0f, float(WinApp::kClientWidth), float(WinApp::kClientHeight), 0.0f, 100.0f);

	transformationMatrixData_->WVP = MathUtility::Multiply(worldMatrix, MathUtility::Multiply(viewMatrix, projectionMatrix));
	transformationMatrixData_->World = worldMatrix;

	// 色は SetColor で materialData_->color に直接書き込まれているので、ここでの処理は不要
}

void Sprite::Draw() {
	ID3D12GraphicsCommandList* commandList = spriteCommon_->GetDxCommon()->GetCommandList();

	// VertexBufferViewを設定
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView_);
	// IndexBufferViewを設定
	commandList->IASetIndexBuffer(&indexBufferView_);

	// マテリアルCBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(kRootParamMaterial, materialResource_->GetGPUVirtualAddress());
	// 座標変換行列CBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(kRootParamTransformation, transformationMatrixResource_->GetGPUVirtualAddress());

	// SRVのDescriptorTableの先頭を設定(テクスチャ番号から、TextureManagerにハンドルを聞く)
	commandList->SetGraphicsRootDescriptorTable(kRootParamTexture, textureManager_->GetSrvHandleGPU(textureIndex_));

	// 描画!(DrawCall/ドローコール)
	commandList->DrawIndexedInstanced(6, 1, 0, 0, 0);
}