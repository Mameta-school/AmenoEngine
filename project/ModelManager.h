#pragma once
#include <string>
#include <unordered_map>

class DirectXCommon;
class TextureManager;
class Model;

// 3Dモデルを1か所で読み込んで管理するクラス
// 同じファイルは、2回読み込まずに、同じモデルを返す
class ModelManager
{
public:
	void Initialize(DirectXCommon* dxCommon, TextureManager* textureManager);
	// 管理しているモデルを、すべて解放する
	void Finalize();

	// モデルを読み込んで、そのモデルを返す(読み込み済みなら、読み込まずに返す)
	// ※ DirectXCommon の PreDraw と PostDraw の間では呼ばないこと
	Model* LoadModel(const std::string& directoryPath, const std::string& filename);
	// 読み込み済みのモデルを探す(なければ nullptr)
	Model* FindModel(const std::string& directoryPath, const std::string& filename);

private:
	// 借りているだけ(解放しない)
	DirectXCommon* dxCommon_ = nullptr;
	TextureManager* textureManager_ = nullptr;

	// ファイルのパス → モデル(このクラスが持ち主。Finalize で delete する)
	std::unordered_map<std::string, Model*> models_;
};