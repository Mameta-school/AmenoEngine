#pragma once
#include <cstdint>
#include <d3d12.h>
#include <wrl.h>
#include "MathUtility.h"

class Object3dCommon;
class Model;

// 3Dオブジェクト(置き方のデータ)。形は Model を借りて描く
class Object3d
{
public:
	void Initialize(Object3dCommon* object3dCommon);
	void Update();
	void Draw();

	// ---------- setter ----------
	// 描画に使うモデルを指定する(借りるだけ。解放はしない)
	void SetModel(Model* model) { model_ = model; }
	void SetScale(const Vector3& scale) { transform_.scale = scale; }
	void SetRotate(const Vector3& rotate) { transform_.rotate = rotate; }
	void SetTranslate(const Vector3& translate) { transform_.translate = translate; }

	// ---------- getter ----------
	const Vector3& GetScale() const { return transform_.scale; }
	const Vector3& GetRotate() const { return transform_.rotate; }
	const Vector3& GetTranslate() const { return transform_.translate; }

private:
	// 座標変換行列データ作成
	void CreateTransformationMatrixData();
	// 平行光源データ作成
	void CreateDirectionalLightData();

	// 座標変換行列データ
	struct TransformationMatrix {
		Matrix4x4 WVP;
		Matrix4x4 World;
	};

	// 平行光源データ
	struct DirectionalLight {
		Vector4 color;
		Vector3 direction;
		float intensity;
	};

	// 3dオブジェクト共通部(借りているだけ)
	Object3dCommon* object3dCommon_ = nullptr;
	// モデル(借りているだけ)
	Model* model_ = nullptr;

	// バッファリソース
	Microsoft::WRL::ComPtr<ID3D12Resource> transformationMatrixResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> directionalLightResource_;
	// バッファリソース内のデータを指すポインタ
	TransformationMatrix* transformationMatrixData_ = nullptr;
	DirectionalLight* directionalLightData_ = nullptr;

	// オブジェクトの位置・回転・拡大
	Transform transform_{};
	// カメラの位置・回転・拡大
	Transform cameraTransform_{};
};