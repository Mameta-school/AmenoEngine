#include "ModelManager.h"
#include "Model.h"
#include <cassert>

void ModelManager::Initialize(DirectXCommon* dxCommon, TextureManager* textureManager) {
	assert(dxCommon);
	assert(textureManager);
	dxCommon_ = dxCommon;
	textureManager_ = textureManager;
}

void ModelManager::Finalize() {
	// 持ち主として、読み込んだモデルをすべて解放する
	for (std::pair<const std::string, Model*>& pair : models_) {
		delete pair.second;
	}
	models_.clear();
}

Model* ModelManager::LoadModel(const std::string& directoryPath, const std::string& filename) {
	// すでに読み込み済みなら、そのモデルを返す(同じファイルを2回読まない)
	Model* found = FindModel(directoryPath, filename);
	if (found != nullptr) {
		return found;
	}

	// 新しく読み込む
	Model* model = new Model();
	model->Initialize(dxCommon_, textureManager_, directoryPath, filename);

	// 登録する
	models_[directoryPath + "/" + filename] = model;
	return model;
}

Model* ModelManager::FindModel(const std::string& directoryPath, const std::string& filename) {
	std::unordered_map<std::string, Model*>::iterator it = models_.find(directoryPath + "/" + filename);
	if (it != models_.end()) {
		return it->second;
	}
	return nullptr;
}