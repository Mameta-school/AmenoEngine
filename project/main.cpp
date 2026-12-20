#include <Windows.h>
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>
#include <strsafe.h>
#include <wrl.h>

#include <dbghelp.h>
#pragma comment(lib, "Dbghelp.lib")
#include <dxgidebug.h>
#pragma comment(lib, "dxguid.lib")

#include "MathUtility.h"
#include "DebugCamera.h"
#include "Logger.h"
#include "WinApp.h"
#include "DirectXCommon.h"
#include "Input.h"
#include "Audio.h"
#include "ShaderCompiler.h"
#include "GraphicsPipeline.h"
#include "ImGuiManager.h"
#include "ResourceUtility.h"
#include "ModelLoader.h"
#include "ParticleSystem.h"
#include "SpriteCommon.h"
#include "Sprite.h"
#include "SrvManager.h"
#include "TextureManager.h"
#include "Object3dCommon.h"
#include "Object3d.h"
#include "Model.h"
#include "ModelManager.h"

#ifdef USE_IMGUI
#include "imgui.h"
#endif

// ===============================================
//  リークチェック / クラッシュダンプ
// ===============================================
struct D3DResourceLeakChecker {
	~D3DResourceLeakChecker() {
		// リソースリークチェック
		Microsoft::WRL::ComPtr<IDXGIDebug1> debug;
		if (SUCCEEDED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(&debug)))) {
			debug->ReportLiveObjects(DXGI_DEBUG_ALL, DXGI_DEBUG_RLO_ALL);
			debug->ReportLiveObjects(DXGI_DEBUG_APP, DXGI_DEBUG_RLO_ALL);
			debug->ReportLiveObjects(DXGI_DEBUG_D3D12, DXGI_DEBUG_RLO_ALL);
		}
	}
};

static LONG WINAPI ExportDump(EXCEPTION_POINTERS* exception) {
	// 時刻を取得して、時刻を名前に入れたファイルを作成。Dumpsディレクトリ以下に出力
	SYSTEMTIME time;
	GetLocalTime(&time);
	wchar_t filePath[MAX_PATH] = { 0 };
	CreateDirectory(L"./Dumps", nullptr);
	StringCchPrintfW(filePath, MAX_PATH, L"./Dumps/%04d-%02d%02d-%02d%02d.dmp", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute);
	HANDLE dumpFileHandle = CreateFile(filePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_WRITE | FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
	// processIdとクラッシュの発生したthreadIdを取得
	DWORD processId = GetCurrentProcessId();
	DWORD threadId = GetCurrentThreadId();
	// 設定情報を入力
	MINIDUMP_EXCEPTION_INFORMATION minidumpInformation{ 0 };
	minidumpInformation.ThreadId = threadId;
	minidumpInformation.ExceptionPointers = exception;
	minidumpInformation.ClientPointers = TRUE;
	// Dumpを出力。MiniDumpNormalは最低限の情報を出力するフラグ
	MiniDumpWriteDump(GetCurrentProcess(), processId, dumpFileHandle, MiniDumpNormal, &minidumpInformation, nullptr, nullptr);
	return EXCEPTION_EXECUTE_HANDLER;
}

// ===============================================
//  本体
// ===============================================
static void Run() {
	// ---------- 基盤 ----------
	WinApp winApp;
	winApp.Initialize();

	DirectXCommon dxCommon;
	dxCommon.Initialize(&winApp);
	ID3D12Device* device = dxCommon.GetDevice();
	ID3D12GraphicsCommandList* commandList = dxCommon.GetCommandList();

	// SRVヒープの管理(0番はImGuiが使うので予約して、1番から確保する)
	SrvManager srvManager;
	srvManager.Initialize(&dxCommon, 1);

	Input* input = new Input();
	input->Initialize(&winApp);

	Audio audio;
	audio.Initialize();
	SoundData soundData1 = audio.LoadWave("Resources/Alarm01.wav");

	ShaderCompiler shaderCompiler;
	shaderCompiler.Initialize();

	ParticleSystem particleSystem;
	particleSystem.Initialize(&dxCommon, &shaderCompiler, &srvManager);

	GraphicsPipeline pipeline;
	pipeline.Initialize(device, &shaderCompiler);

	Object3dCommon object3dCommon;
	object3dCommon.Initialize(&dxCommon, &shaderCompiler);

	SpriteCommon spriteCommon;
	spriteCommon.Initialize(&dxCommon, &shaderCompiler);

	// ---------- モデル(頂点バッファ) ----------
	// 球体
	ModelData sphereModelData = CreateSphereModel();
	VertexBuffer sphereVB = CreateVertexBuffer(device, sphereModelData.vertices);
	// 平面
	ModelData planeModelData = LoadObjFile("resources", "plane.obj");
	VertexBuffer planeVB = CreateVertexBuffer(device, planeModelData.vertices);
	// フェンス
	ModelData fenceModelData = LoadObjFile("resources", "fence.obj");
	VertexBuffer fenceVB = CreateVertexBuffer(device, fenceModelData.vertices);

	// ---------- 定数バッファ ----------
	// マテリアル(球・平面・パーティクル用)
	ConstantBuffer<Material> material = CreateConstantBuffer<Material>(device);
	material.data->color = Vector4(1.0f, 1.0f, 1.0f, 1.0f);
	material.data->enableLighting = true;
	material.data->uvTransform = MathUtility::MakeIdentity4x4();

	// 平行光源
	ConstantBuffer<DirectionalLight> directionalLight = CreateConstantBuffer<DirectionalLight>(device);
	directionalLight.data->color = { 1.0f, 1.0f, 1.0f, 1.0f };
	directionalLight.data->direction = { 0.0f, -1.0f, 1.0f };
	directionalLight.data->intensity = 1.0f;

	// WVP行列
	ConstantBuffer<TransformationMatrix> wvpSphere = CreateConstantBuffer<TransformationMatrix>(device);
	wvpSphere.data->WVP = MathUtility::MakeIdentity4x4();
	wvpSphere.data->World = MathUtility::MakeIdentity4x4();

	ConstantBuffer<TransformationMatrix> wvpPlane = CreateConstantBuffer<TransformationMatrix>(device);
	wvpPlane.data->WVP = MathUtility::MakeIdentity4x4();
	wvpPlane.data->World = MathUtility::MakeIdentity4x4();

	// ---------- Transform / カメラ ----------
	Transform transformSphere{ {0.5f, 0.5f, 0.5f}, {0.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f} };
	Transform transformPlane{ {0.5f, 0.5f, 0.5f}, {0.0f, 3.141592f, 0.0f}, { 1.0f, 0.0f, 0.0f} };
	Transform cameraTransform{ {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -5.0f} };

	const float aspectRatio = float(WinApp::kClientWidth) / float(WinApp::kClientHeight);

	// 通常カメラ
	Matrix4x4 cameraMatrix = MathUtility::MakeAffineMatrix(cameraTransform.scale, cameraTransform.rotate, cameraTransform.translate);
	Matrix4x4 viewMatrix = MathUtility::Inverse(cameraMatrix);
	Matrix4x4 projectionMatrix = MathUtility::MakePerspectiveFovMatrix(0.45f, aspectRatio, 0.1f, 100.0f);

	// デバッグカメラ
	DebugCamera debugCamera;
	debugCamera.Initialize(aspectRatio);
	bool useDebugCamera = false;

	// ImGuiで選ぶスプライトの番号
	int selectedSprite = 0;

	// ---------- テクスチャ ----------
	// SRVの番号は、SrvManager が確保するので、ここでは決めない
	TextureManager* textureManager = new TextureManager();
	textureManager->Initialize(&dxCommon, &srvManager);
	// 読み込むとテクスチャ番号が返ってくる(同じ画像を2回読んでも、同じ番号が返る)
	uint32_t uvCheckerIndex = textureManager->Load("resources/uvChecker.png");
	uint32_t monsterBallIndex = textureManager->Load("resources/monsterBall.png");

	// ---------- 3Dモデルと3Dオブジェクト ----------
	// モデル(形)は、ModelManager がまとめて管理する。同じファイルは1回しか読まない
	ModelManager modelManager;
	modelManager.Initialize(&dxCommon, textureManager);
	Model* planeModel = modelManager.LoadModel("resources", "plane.obj");
	Model* fenceModel = modelManager.LoadModel("resources", "fence.obj");

	// 3Dオブジェクト(置き方)を作る。使うモデルは、1つずつ指定する
	const uint32_t kNumObjects = 3;
	std::vector<Object3d*> object3ds;
	for (uint32_t i = 0; i < kNumObjects; ++i) {
		Object3d* newObject = new Object3d();
		newObject->Initialize(&object3dCommon);
		// 真ん中(1番)だけフェンス、それ以外は平面
		if (i == 1) {
			newObject->SetModel(fenceModel);
		}
		else {
			newObject->SetModel(planeModel);
		}
		object3ds.push_back(newObject);
	}
	// 0番: 平面を左に置く
	object3ds[0]->SetRotate({ 0.0f, 3.141592f, 0.0f });
	object3ds[0]->SetTranslate({ -3.0f, 0.0f, 0.0f });
	// 1番: フェンスを真ん中に置く
	object3ds[1]->SetRotate({ 0.0f, 3.141592f, 0.0f });
	object3ds[1]->SetTranslate({ 0.0f, 0.0f, 0.0f });
	// 2番: 平面を右に置いて、傾ける
	object3ds[2]->SetRotate({ 0.0f, 3.141592f, 0.5f });
	object3ds[2]->SetTranslate({ 3.0f, 0.0f, 0.0f });

	// ---------- スプライト(複数枚) ----------
	const uint32_t kNumSprites = 6;
	std::vector<Sprite*> sprites;
	for (uint32_t i = 0; i < kNumSprites; ++i) {
		// 偶数番はuvChecker、奇数番はmonsterBall(1枚ごとにテクスチャを指定する)
		uint32_t textureIndex = uvCheckerIndex;
		if (i % 2 == 1) {
			textureIndex = monsterBallIndex;
		}

		Sprite* newSprite = new Sprite();
		newSprite->Initialize(&spriteCommon, textureManager, textureIndex);
		// 1枚ずつ設定を変える
		newSprite->SetSize({ 128.0f, 128.0f });
		newSprite->SetPosition({ 20.0f + i * 150.0f, 20.0f });
		sprites.push_back(newSprite);
	}

	bool useMonsterBall = false;
	int currentBlendMode = kBlendModeNormal;

	// ---------- ImGui ----------
	ImGuiManager imGui;
	imGui.Initialize(&winApp, &dxCommon);

	// ===============================================
	//  ゲームループ
	// ===============================================
	Logger::Log("Start game loop");

	while (true) {
		// ウィンドウの×ボタンが押されたら抜ける
		if (winApp.ProcessMessage()) {
			break;
		}

		imGui.Begin();

		// ---------- 更新処理 ----------
		input->Update();

		// 数字の0キーを押した瞬間
		if (input->TriggerKey(DIK_0)) {
			OutputDebugStringA("HIT 0\n");
		}

		// スペースキーが押されたら音を再生
		if (GetAsyncKeyState(VK_SPACE) & 0x8000) {
			audio.PlayWave(soundData1);
		}

		// デバッグカメラの更新
		debugCamera.Update(input->GetKeys());
		Matrix4x4 view = viewMatrix;
		Matrix4x4 proj = projectionMatrix;
		if (useDebugCamera) {
			view = debugCamera.GetViewMatrix();
			proj = debugCamera.GetProjectionMatrix();
		}

		// パーティクルとスプライトの更新
		particleSystem.Update(view, proj);
		for (Sprite* s : sprites) {
			s->Update();
		}

		// 3Dオブジェクトの更新
		for (Object3d* o : object3ds) {
			o->Update();
		}

		// 球体の行列更新
		Matrix4x4 worldMatrixSphere = MathUtility::MakeAffineMatrix(transformSphere.scale, transformSphere.rotate, transformSphere.translate);
		wvpSphere.data->WVP = MathUtility::Multiply(worldMatrixSphere, MathUtility::Multiply(view, proj));
		wvpSphere.data->World = worldMatrixSphere;

		// 平面の行列更新
		Matrix4x4 worldMatrixPlane = MathUtility::MakeAffineMatrix(transformPlane.scale, transformPlane.rotate, transformPlane.translate);
		wvpPlane.data->WVP = MathUtility::Multiply(worldMatrixPlane, MathUtility::Multiply(view, proj));
		wvpPlane.data->World = worldMatrixPlane;

#ifdef USE_IMGUI
		ImGui::Begin("Settings");
		if (ImGui::CollapsingHeader("Camera")) {
			ImGui::Checkbox("DebugCamera (Arrow/WASD/QE)", &useDebugCamera);
		}

		// ---------- Object3d ----------
		if (ImGui::CollapsingHeader("Object3d", ImGuiTreeNodeFlags_DefaultOpen)) {
			for (uint32_t i = 0; i < object3ds.size(); ++i) {
				ImGui::PushID(int(i));
				ImGui::Text("Object3d %d", int(i));

				Vector3 objScale = object3ds[i]->GetScale();
				ImGui::DragFloat3("Scale", &objScale.x, 0.01f);
				object3ds[i]->SetScale(objScale);

				Vector3 objRotate = object3ds[i]->GetRotate();
				ImGui::DragFloat3("Rotate", &objRotate.x, 0.01f);
				object3ds[i]->SetRotate(objRotate);

				Vector3 objTranslate = object3ds[i]->GetTranslate();
				ImGui::DragFloat3("Translate", &objTranslate.x, 0.01f);
				object3ds[i]->SetTranslate(objTranslate);

				ImGui::PopID();
			}
		}

		// ---------- Sprite ----------
		if (ImGui::CollapsingHeader("Sprite")) {
			// 編集するスプライトを選ぶ
			ImGui::SliderInt("Index##Sprite", &selectedSprite, 0, int(kNumSprites) - 1);
			Sprite* target = sprites[selectedSprite];

			// getterで今の値を取り出して、ImGuiで編集して、setterで戻す
			Vector2 spritePosition = target->GetPosition();
			ImGui::DragFloat2("Position##Sprite", &spritePosition.x, 1.0f);
			target->SetPosition(spritePosition);

			float spriteRotation = target->GetRotation();
			ImGui::DragFloat("Rotation##Sprite", &spriteRotation, 0.01f);
			target->SetRotation(spriteRotation);

			Vector4 spriteColor = target->GetColor();
			ImGui::ColorEdit4("Color##Sprite", &spriteColor.x);
			target->SetColor(spriteColor);

			Vector2 spriteSize = target->GetSize();
			ImGui::DragFloat2("Size##Sprite", &spriteSize.x, 1.0f);
			target->SetSize(spriteSize);

			Vector2 spriteAnchor = target->GetAnchorPoint();
			ImGui::DragFloat2("AnchorPoint##Sprite", &spriteAnchor.x, 0.01f, 0.0f, 1.0f);
			target->SetAnchorPoint(spriteAnchor);

			bool spriteFlipX = target->GetIsFlipX();
			ImGui::Checkbox("FlipX##Sprite", &spriteFlipX);
			target->SetIsFlipX(spriteFlipX);

			bool spriteFlipY = target->GetIsFlipY();
			ImGui::Checkbox("FlipY##Sprite", &spriteFlipY);
			target->SetIsFlipY(spriteFlipY);

			Vector2 spriteTexLeftTop = target->GetTextureLeftTop();
			ImGui::DragFloat2("TextureLeftTop##Sprite", &spriteTexLeftTop.x, 1.0f);
			target->SetTextureLeftTop(spriteTexLeftTop);

			Vector2 spriteTexSize = target->GetTextureSize();
			ImGui::DragFloat2("TextureSize##Sprite", &spriteTexSize.x, 1.0f);
			target->SetTextureSize(spriteTexSize);
		}

		if (ImGui::CollapsingHeader("Sphere Transform")) {
			ImGui::DragFloat3("Scale##Sphere", &transformSphere.scale.x, 0.01f);
			ImGui::DragFloat3("Translate##Sphere", &transformSphere.translate.x, 0.01f);
			ImGui::DragFloat3("Rotate##Sphere", &transformSphere.rotate.x, 0.01f);
		}

		if (ImGui::CollapsingHeader("Plane Transform")) {
			ImGui::DragFloat3("Scale##Plane", &transformPlane.scale.x, 0.01f);
			ImGui::DragFloat3("Translate##Plane", &transformPlane.translate.x, 0.01f);
			ImGui::DragFloat3("Rotate##Plane", &transformPlane.rotate.x, 0.01f);
		}

		if (ImGui::CollapsingHeader("Material")) {
			ImGui::ColorEdit4("Color", &material.data->color.x);

			const char* lightingItems[] = { "None", "Lambert", "Half Lambert" };
			ImGui::Combo("Lighting", &material.data->enableLighting, lightingItems, IM_ARRAYSIZE(lightingItems));
		}

		if (ImGui::CollapsingHeader("Blend")) {
			const char* blendItems[] = { "None", "Normal", "Add", "Subtract", "Multiply", "Screen" };
			ImGui::Combo("BlendMode", &currentBlendMode, blendItems, IM_ARRAYSIZE(blendItems));
		}

		if (ImGui::CollapsingHeader("Light")) {
			ImGui::ColorEdit3("LightColor", &directionalLight.data->color.x);
			if (ImGui::DragFloat3("LightDirection", &directionalLight.data->direction.x, 0.01f, -1.0f, 1.0f)) {
				// 入力された値を単位ベクトルに正規化する
				Vector3& dir = directionalLight.data->direction;
				float length = sqrtf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
				if (length > 0.0001f) {
					dir.x /= length;
					dir.y /= length;
					dir.z /= length;
				}
			}
			ImGui::DragFloat("LightIntensity", &directionalLight.data->intensity, 0.01f, 0.0f, 10.0f);
		}

		if (ImGui::CollapsingHeader("Texture")) {
			// パーティクルに使うテクスチャを選ぶ
			int textureIndex = 0;
			if (useMonsterBall) {
				textureIndex = 1;
			}
			ImGui::RadioButton("resources/uvChecker.png", &textureIndex, 0);
			ImGui::RadioButton("resources/monsterBall.png", &textureIndex, 1);
			useMonsterBall = (textureIndex == 1);
		}
		ImGui::End();
#endif
		imGui.End();

		// ---------- 描画処理 ----------
		dxCommon.PreDraw();

		// パーティクルに使うテクスチャを決める
		D3D12_GPU_DESCRIPTOR_HANDLE particleTexture = textureManager->GetSrvHandleGPU(uvCheckerIndex);
		if (useMonsterBall) {
			particleTexture = textureManager->GetSrvHandleGPU(monsterBallIndex);
		}

		// RootSignature と PSOを設定
		pipeline.SetPipeline(commandList, static_cast<BlendMode>(currentBlendMode));
		// 形状を設定。PSOに設定しているものとはまた別。同じものを設定すると考えておけば良い
		commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		// マテリアル / 平行光源 / テクスチャ
		commandList->SetGraphicsRootConstantBufferView(kRootParamMaterial, material.GetGPUAddress());
		commandList->SetGraphicsRootConstantBufferView(kRootParamDirectionalLight, directionalLight.GetGPUAddress());
		commandList->SetGraphicsRootDescriptorTable(kRootParamTexture, particleTexture);

		// ------------------------------------------
		//  球体 (Sphere) の描画
		// ------------------------------------------
		//commandList->SetGraphicsRootConstantBufferView(kRootParamTransformation, wvpSphere.GetGPUAddress());
		//commandList->IASetVertexBuffers(0, 1, &sphereVB.view);
		//commandList->DrawInstanced(sphereVB.vertexCount, 1, 0, 0);

		// ------------------------------------------
		//  平面 (Plane) の描画
		// ------------------------------------------
		//commandList->SetGraphicsRootConstantBufferView(kRootParamTransformation, wvpPlane.GetGPUAddress());
		//commandList->IASetVertexBuffers(0, 1, &planeVB.view);
		//commandList->DrawInstanced(planeVB.vertexCount, 1, 0, 0);

		// ------------------------------------------
		//  パーティクル (Particle) の描画
		// ------------------------------------------
		//particleSystem.Draw(
		//	static_cast<BlendMode>(currentBlendMode),
		//	material.GetGPUAddress(),
		//	directionalLight.GetGPUAddress(),
		//	particleTexture
		//);

		// ------------------------------------------
		//  3Dオブジェクト (3dObject) の描画
		// ------------------------------------------
		object3dCommon.CommonDrawSetting();
		for (Object3d* o : object3ds) {
			o->Draw();
		}

		// ------------------------------------------
		//  スプライト (Sprite) の描画
		// ------------------------------------------
		spriteCommon.CommonDrawSetting();
		commandList->SetGraphicsRootConstantBufferView(kRootParamDirectionalLight, directionalLight.GetGPUAddress());
		for (Sprite* s : sprites) {
			s->Draw();
		}

		// ImGuiの描画コマンドを積む
		imGui.Draw(commandList);

		dxCommon.PostDraw();
	}

	// ---------- 終了処理 ----------
	Logger::Log("End game loop");

	imGui.Finalize();
	audio.Unload(&soundData1);
	audio.Finalize();
	dxCommon.Finalize();
	winApp.Finalize();

	// 借りている側から先に消す(Sprite / Object3d → ModelManager(Model) → TextureManager)
	for (Sprite* s : sprites) {
		delete s;
	}
	sprites.clear();
	for (Object3d* o : object3ds) {
		delete o;
	}
	object3ds.clear();
	modelManager.Finalize();
	delete textureManager;
	delete input;
	input = nullptr;
}

// Windowsアプリでのエントリーポイント(main関数)
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {
	D3DResourceLeakChecker leakCheck;

	HRESULT hr = CoInitializeEx(0, COINIT_MULTITHREADED);
	assert(SUCCEEDED(hr));

	SetUnhandledExceptionFilter(ExportDump);
	Logger::Initialize();

	// ComPtrなどはRun()を抜けるときに解放される(CoUninitializeより前)
	Run();

	CoUninitialize();
	return 0;
}