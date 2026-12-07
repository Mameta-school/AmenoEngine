#pragma once
#include <cstdint>
#include <d3d12.h>
#include <wrl.h>
#include "MathUtility.h"

class SpriteCommon;
class TextureManager;

class Sprite {
public:
	// 初期化
	void Initialize(SpriteCommon* spriteCommon, TextureManager* textureManager, uint32_t textureIndex);
	// 更新
	void Update();
	// 描画
	void Draw();

	// ---------- getter ----------
	const Vector2& GetPosition() const { return position_; }
	float GetRotation() const { return rotation_; }
	const Vector4& GetColor() const { return materialData_->color; }
	const Vector2& GetSize() const { return size_; }
	uint32_t GetTextureIndex() const { return textureIndex_; }
	const Vector2& GetAnchorPoint() const { return anchorPoint_; }
	bool GetIsFlipX() const { return isFlipX_; }
	bool GetIsFlipY() const { return isFlipY_; }
	const Vector2& GetTextureLeftTop() const { return textureLeftTop_; }
	const Vector2& GetTextureSize() const { return textureSize_; }

	// ---------- setter ----------
	void SetPosition(const Vector2& position) { position_ = position; }
	void SetRotation(float rotation) { rotation_ = rotation; }
	void SetColor(const Vector4& color) { materialData_->color = color; }
	void SetSize(const Vector2& size) { size_ = size; }
	// このスプライトに貼るテクスチャを、番号で指定する
	void SetTextureIndex(uint32_t textureIndex);
	// アンカーポイント
	void SetAnchorPoint(const Vector2& anchorPoint) { anchorPoint_ = anchorPoint; }
	// 左右反転
	void SetIsFlipX(bool isFlipX) { isFlipX_ = isFlipX; }
	// 上下反転
	void SetIsFlipY(bool isFlipY) { isFlipY_ = isFlipY; }
	// テクスチャの切り取り範囲
	void SetTextureLeftTop(const Vector2& textureLeftTop) { textureLeftTop_ = textureLeftTop; }
	// テクスチャの切り取り範囲
	void SetTextureSize(const Vector2& textureSize) { textureSize_ = textureSize; }

private:
	// 頂点データ作成
	void CreateVertexData();
	// マテリアルデータ作成
	void CreateMaterialData();
	// 座標変換行列データ作成
	void CreateTransformationMatrixData();
	// 切り取り範囲と表示サイズを、テクスチャの大きさに合わせる
	void AdjustTextureSize();

	// 頂点データ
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

	// 座標変換行列データ
	struct TransformationMatrix {
		Matrix4x4 WVP;
		Matrix4x4 World;
	};

	// スプライト共通部
	SpriteCommon* spriteCommon_ = nullptr;
	// テクスチャ管理
	TextureManager* textureManager_ = nullptr;

	// バッファリソース
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> indexResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> transformationMatrixResource_;
	// バッファリソース内のデータを指すポインタ
	VertexData* vertexData_ = nullptr;
	uint32_t* indexData_ = nullptr;
	Material* materialData_ = nullptr;
	TransformationMatrix* transformationMatrixData_ = nullptr;
	// バッファリソースの使い道を補足するバッファビュー
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
	D3D12_INDEX_BUFFER_VIEW indexBufferView_{};

	// ---------- スプライトの設定項目 ----------
	// 貼るテクスチャの番号
	uint32_t textureIndex_ = 0;
	// 座標
	Vector2 position_ = { 0.0f, 0.0f };
	// 回転角
	float rotation_ = 0.0f;
	// 表示サイズ(ピクセル)
	Vector2 size_ = { 640.0f, 360.0f };
	// アンカーポイント
	Vector2 anchorPoint_ = { 0.0f, 0.0f };
	// 左右フリップ
	bool isFlipX_ = false;
	// 上下フリップ
	bool isFlipY_ = false;
	// テクスチャの切り取り範囲
	Vector2 textureLeftTop_ = { 0.0f, 0.0f };
	Vector2 textureSize_ = { 100.0f, 100.0f };
};