#pragma once

#include "Core/Definitions.h"
#include <synchapi.h>

#define DMA_NO_COPY(Class) \
private: \
	Class(const Class&) = delete; \
	Class& operator=(const Class&) = delete;

#define DMA_NO_COPY_NO_MOVE(Class) \
private: \
	Class(const Class&) = delete; \
	Class(Class&&) = delete; \
	Class& operator=(const Class&) = delete; \
	Class& operator=(Class&&) = delete;

#define DMA_FORCE_INLINE __forceinline

#ifndef  DMA_USE_SHARED_MUTEX
	#if __cplusplus >= 201703L || _MSVC_LANG >= 201703L
		#define DMA_USE_SHARED_MUTEX 1
	#elif defined(_MSC_FULL_VER) && _MSC_FULL_VER >= 190023918 && __cplusplus == 199711L && _MSVC_LANG >= 201703L
		#define DMA_USE_SHARED_MUTEX 1
	#else
		#define DMA_USE_SHARED_MUTEX 0
	#endif
#endif // ! DMA_USE_SHARED_MUTEX

namespace DMA
{
	enum class ESuballocationType
	{
		Unknown,
		Buffer,
		Image_Unknown,
		Image_Linear,
		Image_Optimal
	};

#if DMA_USE_SHARED_MUTEX
	class RWMutexShared
	{
		DMA_NO_COPY_NO_MOVE(RWMutexShared);
	public:
		RWMutexShared() = default;

		DMA_FORCE_INLINE void LockRead() { Mutex.lock_shared(); }
		DMA_FORCE_INLINE void UnlockRead() { Mutex.unlock_shared(); }
		DMA_FORCE_INLINE bool TryLockRead() { return Mutex.try_lock_shared(); }

		DMA_FORCE_INLINE void LockWrite() { Mutex.lock(); }
		DMA_FORCE_INLINE void UnlockWrite() { Mutex.unlock(); }
		DMA_FORCE_INLINE bool TryLockWrite() { return Mutex.try_lock(); }
	private:
		std::shared_mutex Mutex;
	};

	using RWMutex = RWMutexShared;
#elif defined(_WIN32) && defined(WINVER) && defined(SRWLOCK_INIT) && WINVER >= 0x0600
	class RWMutexSlim
	{
		DMA_NO_COPY_NO_MOVE(RWMutexSlim);
	public:
		RWMutexSlim() { InitializeSRWLock(&Lock); }

		DMA_FORCE_INLINE void LockRead() { AcquireSRWLockShared(&Lock); }
		DMA_FORCE_INLINE void UnlockRead() { ReleaseSRWLockShared(&Lock); }
		DMA_FORCE_INLINE bool TryLockRead() { return TryAcquireSRWLockShared(&Lock); }

		DMA_FORCE_INLINE void LockWrite() { AcquireSRWLockExclusive(&Lock); }
		DMA_FORCE_INLINE void UnlockWrite() { ReleaseSRWLockExclusive(&Lock); }
		DMA_FORCE_INLINE bool TryLockWrite() { return TryAcquireSRWLockExclusive(&Lock); }
	private:
		SRWLOCK Lock;
	};

	using RWMutex = RWMutexSlim;
#else
	class RWMutexDefault
	{
		DMA_NO_COPY_NO_MOVE(RWMutexDefault);
	public:
		RWMutexDefault() = default;

		DMA_FORCE_INLINE void LockRead() { Mutex.lock(); }
		DMA_FORCE_INLINE void UnlockRead() { Mutex.unlock(); }
		DMA_FORCE_INLINE bool TryLockRead() { return Mutex.try_lock(); }

		DMA_FORCE_INLINE void LockWrite() { Mutex.lock(); }
		DMA_FORCE_INLINE void UnlockWrite() { Mutex.unlock(); }
		DMA_FORCE_INLINE bool TryLockWrite() { return Mutex.try_lock(); }
	private:
		std::mutex Mutex;
	};

	using RWMutex = RWMutexDefault;
#endif
}
