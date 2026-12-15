#pragma once

#include "Core/Singleton.h"
#include "Core/String.h"
#include "Asset/Asset.h"
#include "Asset/AssetMetaData.h"
#include "Asset/AssetImporters/AssetLoader.h"

#include <atomic>
#include <mutex>

class AssetDatabase : public Singleton<AssetDatabase>
{
public:
	void Initialize();
	void Finalize();
	/// Dispatches asset load completion callbacks. Call once per frame from the main thread.
	void Tick();

	inline void RequestLoad(AssetLoadRequest& Request)
	{
		AssetLoadRequests Requests{ Request };
		RequestLoad(Requests);
		Request = std::move(Requests.front());
	}

	void RequestLoad(AssetLoadRequests& Requests);

	inline bool Unload(const AssetLoadRequest& Request)
	{
		return Unload(GetUnifiedAssetPath(Request.Path));
	}

	inline bool CancelLoad(const AssetLoadRequest& Request)
	{
		return CancelLoad(GetUnifiedAssetPath(Request.Path));
	}

	bool Unload(const std::filesystem::path& Path);

	bool CancelLoad(const std::filesystem::path& Path);
private:
	struct AssetLoadState
	{
		AssetLoader* Loader = nullptr;
		std::shared_ptr<Asset> Target;
		std::atomic<bool> Completed{ false };
		std::atomic<bool> Succeeded{ false };
	};

	struct AssetLoadTask
	{
		std::shared_ptr<class TFTask> Task;
		std::shared_ptr<Asset> Target;
		std::shared_ptr<AssetLoadState> State;
		std::vector<AssetLoadRequest> PendingRequests;
		bool CompletionHandled = true;
	};

	inline static std::filesystem::path GetUnifiedAssetPath(const string& Path, bool Lowercase = false)
	{
		std::string UnifiedPath = Lowercase ? Path.lowercase() : Path;
		return std::filesystem::path(UnifiedPath).make_preferred();
	}

	AssetLoader* FindAssetLoader(const string& Extension);

	void CreateAssetLoaders();

	void ProcessAssetLoadRequest(AssetLoadRequest& Request);
	void ProcessCompletedTasks();

	std::unordered_map<std::filesystem::path, AssetLoadTask> m_AssetLoadTasks;
	std::vector<std::unique_ptr<AssetLoader>> m_AssetLoaders;

	std::mutex m_Lock;
};

class AssetDatabase2 : public Singleton<AssetDatabase>
{
public:
	bool HasAsset(std::string_view AssetPath) const;
	
};
