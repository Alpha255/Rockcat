#include "Asset/AssetDatabase.h"
#include "Core/SpdLogging.h"
#include "Asset/AssetImporters/TextureLoader.h"
#include "Asset/AssetImporters/AssimpSceneLoader.h"
#include "Async/Task.h"

void AssetDatabase::Initialize()
{
	CreateAssetLoaders();
}

void AssetDatabase::Finalize()
{
	std::vector<std::shared_ptr<TFTask>> Tasks;
	{
		std::lock_guard Locker(m_Lock);
		Tasks.reserve(m_AssetLoadTasks.size());
		for (auto& It : m_AssetLoadTasks)
		{
			if (It.second.Task)
			{
				Tasks.push_back(It.second.Task);
			}
		}
	}

	for (auto& Task : Tasks)
	{
		if (Task && Task->IsDispatched() && !Task->IsCompleted())
		{
			Task->Wait();
		}
	}

	ProcessCompletedTasks();

	{
		std::lock_guard Locker(m_Lock);
		m_AssetLoadTasks.clear();
		m_AssetLoaders.clear();
	}
}

void AssetDatabase::Tick()
{
	ProcessCompletedTasks();
}

void AssetDatabase::CreateAssetLoaders()
{
	m_AssetLoaders.clear();
	m_AssetLoaders.emplace_back(std::make_unique<TextureLoader>());
	m_AssetLoaders.emplace_back(std::make_unique<AssimpSceneLoader>());
}

AssetLoader* AssetDatabase::FindAssetLoader(const string& Extension)
{
	for (auto& Loader : m_AssetLoaders)
	{
		if (Loader->IsSupportedFormat(Extension))
		{
			return Loader.get();
		}
	}

	return nullptr;
}

void AssetDatabase::RequestLoad(AssetLoadRequests& Requests)
{
	for (auto& Request : Requests)
	{
		ProcessAssetLoadRequest(Request);
	}
}

void AssetDatabase::ProcessAssetLoadRequest(AssetLoadRequest& Request)
{
	const std::filesystem::path UnifiedPath = GetUnifiedAssetPath(Request.Path);
	if (!std::filesystem::exists(UnifiedPath))
	{
		LOG_ERROR(LogAsset, "The target asset \"{}\" is not exists.", Request.Path);
		return;
	}

	const std::string Extension = UnifiedPath.extension().string();
	AssetLoader* Loader = FindAssetLoader(Extension);
	if (!Loader)
	{
		LOG_ERROR(LogAsset, "The target asset \"{}\" is not supported yet.", Request.Path);
		return;
	}

	/// A forced reload must not race with the previous load of the same path. The wait happens
	/// outside the lock so the worker can finish and Tick can still collect other completions.
	if (Request.ForceReload)
	{
		std::shared_ptr<TFTask> ExistingTask;
		{
			std::lock_guard Locker(m_Lock);
			auto It = m_AssetLoadTasks.find(UnifiedPath);
			if (It != m_AssetLoadTasks.end())
			{
				ExistingTask = It->second.Task;
			}
		}

		if (ExistingTask && ExistingTask->IsDispatched())
		{
			ExistingTask->Wait();
		}
		ProcessCompletedTasks();
	}

	std::shared_ptr<TFTask> TaskToTrigger;
	std::shared_ptr<AssetLoadState> StateForFallback;
	AssetLoader* LoaderForFallback = nullptr;
	std::shared_ptr<Asset> TargetForFallback;
	bool TriggerTask = false;
	bool SyncWait = false;
	bool NotifyImmediately = false;
	Asset::EStatus ImmediateStatus = Asset::EStatus::None;

	{
		std::lock_guard Locker(m_Lock);
		auto It = m_AssetLoadTasks.find(UnifiedPath);
		const bool NeedNewTask = (It == m_AssetLoadTasks.end()) || Request.ForceReload;

		if (NeedNewTask)
		{
			auto Target = Loader->CreateAsset(UnifiedPath);
			auto State = std::make_shared<AssetLoadState>();
			State->Loader = Loader;
			State->Target = Target;

			auto Task = std::make_shared<TFTask>(
				string::format("LoadAsset:{}", UnifiedPath.filename().string()),
				[State]()
				{
					bool Succeeded = false;
					if (State && State->Loader && State->Target)
					{
						Succeeded = State->Loader->Load(*State->Target);
					}

					State->Succeeded.store(Succeeded, std::memory_order_release);
					State->Completed.store(true, std::memory_order_release);
				});

			AssetLoadTask NewTask;
			NewTask.Task = Task;
			NewTask.Target = Target;
			NewTask.State = State;
			NewTask.CompletionHandled = false;

			It = m_AssetLoadTasks.insert_or_assign(UnifiedPath, std::move(NewTask)).first;

			Request.Target = Target;
			It->second.PendingRequests.push_back(Request);

			TaskToTrigger = Task;
			StateForFallback = State;
			LoaderForFallback = Loader;
			TargetForFallback = Target;
			TriggerTask = true;
			SyncWait = !Request.Async;
		}
		else
		{
			AssetLoadTask& Existing = It->second;
			Request.Target = Existing.Target;

			if (Existing.State &&
				Existing.State->Completed.load(std::memory_order_acquire) &&
				Existing.CompletionHandled)
			{
				ImmediateStatus = Existing.State->Succeeded.load(std::memory_order_acquire)
					? Asset::EStatus::Ready
					: Asset::EStatus::LoadFailed;
				NotifyImmediately = true;
			}
			else
			{
				Existing.PendingRequests.push_back(Request);

				if (Existing.Task && !Existing.Task->IsDispatched())
				{
					TaskToTrigger = Existing.Task;
					StateForFallback = Existing.State;
					LoaderForFallback = Existing.State ? Existing.State->Loader : nullptr;
					TargetForFallback = Existing.Target;
					TriggerTask = true;
				}
				SyncWait = !Request.Async;
			}
		}
	}

	if (NotifyImmediately)
	{
		Request.SetAssetStatus(ImmediateStatus);
		return;
	}

	Request.SetAssetStatus(Asset::EStatus::Loading);

	if (TriggerTask)
	{
		if (!TaskToTrigger->Trigger() && !TaskToTrigger->IsDispatched())
		{
			/// No executor was available. Load on the calling thread so the request cannot stay
			/// Loading forever. A task that is already dispatched is simply being waited for below.
			if (StateForFallback && LoaderForFallback && TargetForFallback)
			{
				const bool Succeeded = LoaderForFallback->Load(*TargetForFallback);
				StateForFallback->Succeeded.store(Succeeded, std::memory_order_release);
				StateForFallback->Completed.store(true, std::memory_order_release);
			}
		}
	}

	if (SyncWait)
	{
		if (TaskToTrigger)
		{
			TaskToTrigger->Wait();
		}
		else
		{
			std::shared_ptr<TFTask> ExistingTask;
			{
				std::lock_guard Locker(m_Lock);
				auto It = m_AssetLoadTasks.find(UnifiedPath);
				if (It != m_AssetLoadTasks.end())
				{
					ExistingTask = It->second.Task;
				}
			}

			if (ExistingTask && ExistingTask->IsDispatched())
			{
				ExistingTask->Wait();
			}
		}

		ProcessCompletedTasks();
	}
}

void AssetDatabase::ProcessCompletedTasks()
{
	std::vector<std::pair<AssetLoadRequest, Asset::EStatus>> CompletedRequests;
	{
		std::lock_guard Locker(m_Lock);

		for (auto& It : m_AssetLoadTasks)
		{
			AssetLoadTask& Task = It.second;
			if (Task.CompletionHandled || !Task.State || !Task.State->Completed.load(std::memory_order_acquire))
			{
				continue;
			}

			Task.CompletionHandled = true;
			const Asset::EStatus Status = Task.State->Succeeded.load(std::memory_order_acquire)
				? Asset::EStatus::Ready
				: Asset::EStatus::LoadFailed;

			if (Task.PendingRequests.empty())
			{
				AssetLoadRequest Request;
				Request.Path = It.first.string();
				Request.Target = Task.Target;
				CompletedRequests.emplace_back(std::move(Request), Status);
			}
			else
			{
				for (auto& Request : Task.PendingRequests)
				{
					CompletedRequests.emplace_back(std::move(Request), Status);
				}
				Task.PendingRequests.clear();
			}
		}
	}

	for (auto& [Request, Status] : CompletedRequests)
	{
		Request.SetAssetStatus(Status);
	}
}

bool AssetDatabase::Unload(const std::filesystem::path& Path)
{
	std::lock_guard Locker(m_Lock);

	auto It = m_AssetLoadTasks.find(Path);
	if (It != m_AssetLoadTasks.end())
	{
		return true;
	}

	return false;
}

bool AssetDatabase::CancelLoad(const std::filesystem::path& Path)
{
	std::lock_guard Locker(m_Lock);

	auto It = m_AssetLoadTasks.find(Path);
	if (It != m_AssetLoadTasks.end())
	{
		return true;
	}

	return false;
}
