#pragma once

#include "Core/Name.h"
#include "Core/SpdLogging.h"
#include "Async/TaskEvent.h"

#pragma warning(push)
#pragma warning(disable:4324)
#include <taskflow/utility/traits.hpp>
#include <taskflow/taskflow.hpp>
#include <taskflow/core/task.hpp>
#include <taskflow/algorithm/for_each.hpp>
#pragma warning(pop)

class TFTask : public NoneCopyable
{
public:
	TFTask(Name&& InName, ETFTaskThread Thread = ETFTaskThread::WorkerThread, ETFTaskPriority Priority = ETFTaskPriority::Normal)
		: Thread(Thread)
		, Priority(Priority)
		, TaskName(std::move(InName))
	{
	}

	template<class LAMBDA>
	TFTask(Name&& InName, LAMBDA&& Lambda, ETFTaskThread Thread = ETFTaskThread::WorkerThread, ETFTaskPriority Priority = ETFTaskPriority::Normal)
		: Thread(Thread)
		, Priority(Priority)
		, TaskName(std::move(InName))
		, TaskFunc(std::move([Func = std::forward<LAMBDA>(Lambda)]() { Func(); }))
	{
	}

	TFTask(TFTask&& Other) noexcept = delete;

	virtual ~TFTask();

	inline bool IsCompleted() const
	{
		// A task that has not been dispatched yet is *pending*, not completed: Trigger() defers
		// dispatching while the task still holds references from prerequisites living on another
		// executor, and such a task has obviously not run yet.
		return Completed.load(std::memory_order_acquire);
	}

	inline bool IsDispatched() const { return Dispatched.load(std::memory_order_acquire); }

	inline bool IsCanceled() const { return Canceled.load(std::memory_order_acquire); }

	inline const Name& GetName() const { return TaskName; }

	void AddPrerequisite(TFTask& Prerequisite);

	bool Trigger();

	bool Restart();

	bool Wait();

	bool WaitForSeconds(size_t Seconds);

	bool WaitForMilliseconds(size_t Milliseconds);

	static bool IsGameThread();
	static bool IsRenderThread();
	static bool IsWorkerThread();

	template<class LAMBDA>
	static std::shared_ptr<TFTask> Launch(Name&& InName, LAMBDA&& Lambda, ETFTaskThread Thread = ETFTaskThread::WorkerThread, ETFTaskPriority Priority = ETFTaskPriority::Normal)
	{
		auto Task = std::make_shared<TFTask>(std::forward<Name>(InName), std::forward<LAMBDA>(Lambda), Thread, Priority);
		Task->Trigger();
		return Task;
	}

	template<class LAMBDA>
	static std::shared_ptr<TFTask> Launch(Name&& InName, LAMBDA&& Lambda, std::vector<TFTask*>&& PrerequisiteTasks, ETFTaskThread Thread = ETFTaskThread::WorkerThread, ETFTaskPriority Priority = ETFTaskPriority::Normal)
	{
		auto Task = std::make_shared<TFTask>(std::forward<Name>(InName), std::forward<LAMBDA>(Lambda), Thread, Priority);
		for (auto PrerequisiteTask : PrerequisiteTasks)
		{
			Task->AddPrerequisite(*PrerequisiteTask);
		}

		Task->Trigger();
		return Task;
	}

	template<class Iterator, class LAMBDA>
	static TFTaskEventPtr ParallelFor(Iterator&& Begin, Iterator&& End, LAMBDA&& Lambda, ETFTaskThread Thread = ETFTaskThread::WorkerThread, ETFTaskPriority Priority = ETFTaskPriority::Normal)
	{
		assert(Thread < ETFTaskThread::Num);

		tf::Taskflow TFTaskFlow;
		TFTaskFlow.for_each(Begin, End, std::forward<LAMBDA>(Lambda));
		return DispatchTaskFlow(std::move(TFTaskFlow), Thread, Priority);
	}

	template<class Iterator, class LAMBDA>
	static TFTaskEventPtr ParallelSort(Iterator&& Begin, Iterator&& End, LAMBDA&& Lambda, ETFTaskThread Thread = ETFTaskThread::WorkerThread, ETFTaskPriority Priority = ETFTaskPriority::Normal)
	{
		assert(Thread < ETFTaskThread::Num);

		tf::Taskflow TFTaskFlow;
		TFTaskFlow.sort(Begin, End, std::forward<LAMBDA>(Lambda));
		return DispatchTaskFlow(std::move(TFTaskFlow), Thread, Priority);
	}
protected:
	static TFTaskEventPtr DispatchTaskFlow(tf::Taskflow&&, ETFTaskThread Thread, ETFTaskPriority Priority);

	void TriggerSubsequents();

	bool TryCancel();

	inline tf::AsyncTask GetAsyncTask() const
	{
		std::lock_guard<std::mutex> Locker(Lock);
		return AsyncTask;
	}

	inline void SetCanceled(bool InCanceled) { this->Canceled.store(InCanceled, std::memory_order_release); }

	virtual void Execute();

	inline friend bool IsSameExecutor(const TFTask& Task1, const TFTask& Task2) { return Task1.Thread == Task2.Thread && Task1.Priority == Task2.Priority; }

	inline bool HasAnyRef() const { return NumRef.load(std::memory_order_acquire) > 0u; }
	inline void AddRef() { NumRef.fetch_add(1u, std::memory_order_relaxed); }
	inline bool ReleaseRef()
	{
		uint32_t Current = NumRef.load(std::memory_order_acquire);

		while (Current > 0u)
		{
			if (NumRef.compare_exchange_weak(Current, Current - 1u, std::memory_order_acq_rel, std::memory_order_acquire))
			{
				return Current == 1u;
			}
		}

		assert(false);
		return false;
	}
private:
	ETFTaskThread Thread = ETFTaskThread::WorkerThread;
	ETFTaskPriority Priority = ETFTaskPriority::Normal;

	Name TaskName;

	std::unordered_set<TFTask*> Prerequisites;
	std::unordered_set<TFTask*> Subsequents;

	mutable std::mutex Lock;
	std::atomic<bool> Canceled{ false };
	std::atomic<bool> Dispatched{ false };
	std::atomic<bool> Completed{ false };

	std::atomic<uint32_t> NumRef{ 0u };

	std::function<void()> TaskFunc;

	tf::AsyncTask AsyncTask;
	std::shared_ptr<std::future<void>> Future;
};

DECLARE_LOGGER_CATEGORY(LogTaskFlow);
