#include "Object3d.h"
#include "Object3dCommon.h"
#include "Model.h"
#include "ResourceUtility.h"
#include "GraphicsPipeline.h"	// kRootParam... の番号
#include "WinApp.h"
#include <cassert>

void Object3d::Initialize(Object3dCommon* object3dCommon) {
	assert(object3dCommon);
	// 引数で受け取ってメンバ変数に記録する
	this->object3dCommon_ = object3dCommon;

	CreateTransformationMatrixData();
	CreateDirectionalLightData();

	// Transform変数を作る
	transform_ = { {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f} };
	cameraTransform_ = { {1.0f, 1.0f, 1.0f}, {0.3f, 0.0f, 0.0f}, {0.0f, 4.0f, -10.0f} };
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
	// モデルが設定されていないと描けない
	assert(model_);

	ID3D12GraphicsCommandList* commandList = object3dCommon_->GetDxCommon()->GetCommandList();

	// 座標変換行列CBufferの場所を設定(置き場所ごとに違う)
	commandList->SetGraphicsRootConstantBufferView(kRootParamTransformation, transformationMatrixResource_->GetGPUVirtualAddress());
	// 平行光源CBufferの場所を設定
	commandList->SetGraphicsRootConstantBufferView(kRootParamDirectionalLight, directionalLightResource_->GetGPUVirtualAddress());

	// 形の描画は、モデルに任せる
	model_->Draw();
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
	// 書き込むためのアドレスを取得して、directionalLightData_ に割り当てる
	directionalLightResource_->Map(0, nullptr, reinterpret_cast<void**>(&directionalLightData_));

	// 初期値を書き込む
	directionalLightData_->color = { 1.0f, 1.0f, 1.0f, 1.0f };
	directionalLightData_->direction = { 0.0f, -0.707f, 0.707f };
	directionalLightData_->intensity = 1.0f;
}