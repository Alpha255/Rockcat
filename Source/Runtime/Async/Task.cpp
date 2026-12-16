#include "Async/Task.h"
#include "Async/TaskExecutorManager.h"
#include "Application/Application.h"

DEFINE_LOGGER_CATEGORY(LogTaskFlow);

struct SetThreadPriorityScoped
{
	SetThreadPriorityScoped(ETFTaskPriority Priority)
		: SkipPriorityChange(!TFTask::IsWorkerThread() || Priority == ETFTaskPriority::Normal)
	{
		if (!SkipPriorityChange)
		{
			Application::SetThreadPriority(std::this_thread::get_id(), Priority);
		}
	}

	~SetThreadPriorityScoped()
	{
		if (!SkipPriorityChange)
		{
			Application::SetThreadPriority(std::this_thread::get_id(), ETFTaskPriority::Normal);
		}
	}

	bool SkipPriorityChange;
};

TFTaskEventPtr TFTask::DispatchTaskFlow(tf::Taskflow&& Flow, ETFTaskThread Thread, ETFTaskPriority Priority)
{
	if (auto Executor = TFTaskExecutorManager::Get().GetExecutor(Thread, Priority))
	{
		return std::make_shared<TFTaskEvent>(std::move(Executor->run(std::forward<tf::Taskflow>(Flow))));
	}

	return nullptr;
}

void TFTask::AddPrerequisite(TFTask& Prerequisite)
{
	assert(IsSameExecutor(*this, Prerequisite) || !IsDispatched());

	std::scoped_lock Locker(Lock, Prerequisite.Lock);

	Prerequisites.insert(&Prerequisite);

	if (!IsSameExecutor(*this, Prerequisite))
	{
		Prerequisite.Subsequents.insert(this);
		AddRef();
	}
}

void TFTask::Execute()
{
	if (TaskFunc)
	{
		TaskFunc();
	}
}

void TFTask::TriggerSubsequents()
{
	std::vector<TFTask*> LocalSubsequents;

	{
		std::lock_guard<std::mutex> Locker(Lock);
		LocalSubsequents.assign(this->Subsequents.begin(), this->Subsequents.end());
	}

	for (auto Subsequent : LocalSubsequents)
	{
		if (Subsequent && Subsequent->ReleaseRef())
		{
			Subsequent->Trigger();
		}
	}
}

bool TFTask::Restart()
{
	if (!IsDispatched() || !IsCompleted())
	{
		return false;
	}

	{
		std::lock_guard<std::mutex> Locker(Lock);
		AsyncTask.reset();
		Future.reset();
	}

	SetCanceled(false);
	Completed.store(false, std::memory_order_release);
	Dispatched.store(false, std::memory_order_release);

	return Trigger();
}

bool TFTask::Trigger()
{
	bool Expected = false;
	if (!Dispatched.compare_exchange_strong(Expected, true, std::memory_order_acq_rel, std::memory_order_acquire))
	{
		return false;
	}

	if (IsCanceled() || HasAnyRef())
	{
		Dispatched.store(false, std::memory_order_release);
		return false;
	}

	auto Executor = TFTaskExecutorManager::Get().GetExecutor(Thread, Priority);
	if (!Executor)
	{
		Dispatched.store(false, std::memory_order_release);
		return false;
	}

	std::vector<TFTask*> LocalPrerequisites;
	{
		std::lock_guard<std::mutex> Locker(Lock);
		LocalPrerequisites.assign(this->Prerequisites.begin(), this->Prerequisites.end());
	}

	std::vector<tf::AsyncTask> PrerequisiteTasks;
	PrerequisiteTasks.reserve(LocalPrerequisites.size());

	for (auto Prerequisite : LocalPrerequisites)
	{
		if (!Prerequisite)
		{
			continue;
		}

		Prerequisite->Trigger();

		// Prerequisites running on another executor are already enforced by the reference
		// counting in AddPrerequisite()/TriggerSubsequents(): this task is not dispatched until
		// every one of them released its reference, so they have all finished by now.
		// Their tf::AsyncTask must NOT be handed to this executor either, because
		// tf::Executor::_process_dependent_async() pushes our node into the predecessor node's
		// edge list, which makes the *other* executor schedule and tear down a node that belongs
		// to this one.
		if (!IsSameExecutor(*this, *Prerequisite))
		{
			continue;
		}

		const tf::AsyncTask PrerequisiteTask = Prerequisite->GetAsyncTask();
		if (!PrerequisiteTask.empty())
		{
			PrerequisiteTasks.emplace_back(PrerequisiteTask);
		}
	}

	std::pair<tf::AsyncTask, std::future<void>> Result = Executor->dependent_async([this]() {
		Execute();

		// Publish the completion as soon as our own work is done. TriggerSubsequents() runs
		// afterwards and can dispatch (and wait on) downstream tasks, which would otherwise keep
		// this task reporting "not completed" long after it actually finished.
		Completed.store(true, std::memory_order_release);

		TriggerSubsequents();
	}, PrerequisiteTasks.begin(), PrerequisiteTasks.end());

	{
		std::lock_guard<std::mutex> Locker(Lock);
		AsyncTask = std::move(Result.first);
		Future = std::make_shared<std::future<void>>(std::move(Result.second));
	}

	return true;
}

bool TFTask::Wait()
{
	std::shared_ptr<std::future<void>> LocalFuture;
	{
		std::lock_guard<std::mutex> Locker(Lock);
		LocalFuture = this->Future;
	}

	if (!LocalFuture)
	{
		return false;
	}

	if (!LocalFuture->valid())
	{
		return Completed.load(std::memory_order_acquire);
	}

	LocalFuture->get();
	return true;
}

bool TFTask::WaitForSeconds(size_t Seconds)
{
	return WaitForMilliseconds(Seconds * 1000u);
}

bool TFTask::WaitForMilliseconds(size_t Milliseconds)
{
	std::shared_ptr<std::future<void>> LocalFuture;
	{
		std::lock_guard<std::mutex> Locker(Lock);
		LocalFuture = this->Future;
	}

	if (!LocalFuture)
	{
		return false;
	}

	if (!LocalFuture->valid())
	{
		return Completed.load(std::memory_order_acquire);
	}

	return LocalFuture->wait_for(std::chrono::milliseconds(Milliseconds)) == std::future_status::ready;
}

bool TFTask::TryCancel()
{
	if (IsDispatched())
	{
		return false;
	}

	SetCanceled(true);
	return true;
}

TFTask::~TFTask()
{
	if (IsDispatched() && !IsCompleted())
	{
		LOG_WARNING(LogTaskFlow, "Unexpected wait by task: {}", GetName().Get());

		try
		{
			Wait();
		}
		catch (const std::exception& Exception)
		{
			LOG_ERROR(LogTaskFlow, "Task \"{}\" threw an exception: {}", GetName().Get(), Exception.what());
		}
		catch (...)
		{
			LOG_ERROR(LogTaskFlow, "Task \"{}\" threw an unknown exception.", GetName().Get());
		}
	}
}

//void TaskFlow::FrameSync(bool AllowOneFrameLag)
//{
//	if (SeparateRenderThread)
//	{
//		struct FrameSyncTask : public Task
//		{
//		protected:
//			virtual void ExecuteImpl() {}
//		};
//		static FrameSyncTask s_FrameSyncTask;
//
//		ThreadSyncEvents[ThreadEventIndex] = DispatchTask(s_FrameSyncTask, ETFTaskThread::RenderThread);
//
//		if (AllowOneFrameLag)
//		{
//			ThreadEventIndex = (ThreadEventIndex + 1u) % ThreadSyncEvents.size();
//		}
//
//		if (ThreadSyncEvents[ThreadEventIndex])
//		{
//			if (SeparateGameThread)
//			{
//				auto GameThreadCompledEvent = DispatchTask(s_FrameSyncTask, ETFTaskThread::GameThread);
//				do {
//					GameThreadCompledEvent->WaitForMilliseconds(1u);
//				} while (!GameThreadCompledEvent->IsCompleted());
//			}
//
//			ThreadSyncEvents[ThreadEventIndex]->Wait();
//			ThreadSyncEvents[ThreadEventIndex].reset();
//		}
//	}
//}
