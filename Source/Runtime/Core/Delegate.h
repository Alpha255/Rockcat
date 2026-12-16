#pragma once

#include "Core/Definitions.h"

/// From https://github.com/simco50/CppDelegates

#if __cplusplus >= 201703L
	#define NO_DISCARD [[nodiscard]]
#else
	#define NO_DISCARD
#endif

struct IDelegatesInternal
{
	template<bool IsConst, class TObject, class TRet, class ...TArgs>
	struct MemberFunction;

	template<class TObject, class TRet, class ...TArgs>
	struct MemberFunction<true, TObject, TRet, TArgs...>
	{
		using Type = TRet(TObject::*)(TArgs...) const;
	};

	template<class TObject, class TRet, class ...TArgs>
	struct MemberFunction<false, TObject, TRet, TArgs...>
	{
		using Type = TRet(TObject::*)(TArgs...);
	};
};

template<class TRet, class ...TArgs>
class IDelegate
{
public:
	IDelegate() = default;
	virtual ~IDelegate() noexcept = default;

	virtual TRet Execute(TArgs&&... Args) = 0;
};

template<class TRet, class ...TArgs>
class StaticDelegate;

template<class TRet, class ...TArgs, class ...TArgs2>
class StaticDelegate<TRet(TArgs...), TArgs2...> : public IDelegate<TRet, TArgs...>
{
public:
	using Function = TRet(*)(TArgs..., TArgs2...);

	StaticDelegate(Function Executer, TArgs2&&... Args2)
		: Executer(Executer)
		, Args(std::forward<TArgs2>(Args2)...)
	{
	}

	StaticDelegate(Function Executer, const std::tuple<TArgs2...>& Args2)
		: Executer(Executer)
		, Args(Args2)
	{
	}

	TRet Execute(TArgs&&... Args) override final
	{
		return ExecuteInternal(std::forward<TArgs>(Args)..., std::index_sequence_for<TArgs2...>());
	}
private:
	Function Executer;
	std::tuple<TArgs2...> Args;

	template<size_t... ArgIndex>
	TRet ExecuteInternal(TArgs&&... Args, std::index_sequence<ArgIndex...>)
	{
		return Executer(std::forward<TArgs>(Args)..., std::get<ArgIndex>(Args)...);
	}
};

template<bool IsConst, class T, class TRet, class ...TArgs>
class RawDelegate;

template<bool IsConst, class T, class TRet, class ...TArgs, class ...TArgs2>
class RawDelegate<IsConst, T, TRet(TArgs...), TArgs2...> : public IDelegate<TRet, TArgs...>, private IDelegatesInternal
{
public:
	using Function = typename IDelegatesInternal::MemberFunction<IsConst, T, TRet, TArgs..., TArgs2...>::Type;

	RawDelegate(T* Object, Function Executer, TArgs2&&... Args2)
		: Object(Object)
		, Executer(Executer)
		, Args(std::forward<TArgs2>(Args2)...)
	{
	}

	RawDelegate(T* Object, Function Executer, const std::tuple<TArgs2...>& Args2)
		: Object(Object)
		, Executer(Executer)
		, Args(Args2)
	{
	}

	TRet Execute(TArgs&&... Args) override final
	{
		return ExecuteInternal(std::forward<TArgs>(Args)..., std::index_sequence_for<TArgs2...>());
	}
private:
	T* Object;
	Function Executer;
	std::tuple<TArgs2...> Args;

	template<size_t... ArgIndex>
	TRet ExecuteInternal(TArgs&&... Args, std::index_sequence<ArgIndex...>)
	{
		if (!Object)
		{
			return TRet();
		}

		return (Object->*Executer)(std::forward<TArgs>(Args)..., std::get<ArgIndex>(Args)...);
	}
};

template<class TLambda, class TRet, class ...TArgs>
class LambdaDelegate;

template<class TLambda, class TRet, class ...TArgs, class ...TArgs2>
class LambdaDelegate<TLambda, TRet(TArgs...), TArgs2...> : public IDelegate<TRet, TArgs...>
{
public:
	explicit LambdaDelegate(TLambda&& Lambda, TArgs2&&... Args)
		: Lambda(std::forward<TLambda>(Lambda))
		, Args(std::forward<TArgs2>(Args)...)
	{
	}

	explicit LambdaDelegate(TLambda&& Lambda, const std::tuple<TArgs2...>& Args)
		: Lambda(std::forward<TLambda>(Lambda))
		, Args(Args)
	{
	}

	TRet Execute(TArgs&&... Args) override final
	{
		return ExecuteInternal(std::forward<TArgs>(Args)..., std::index_sequence_for<TArgs2...>());
	}
private:
	TLambda Lambda;
	std::tuple<TArgs2...> Args;

	template<size_t... ArgIndex>
	TRet ExecuteInternal(TArgs&&... Args, std::index_sequence<ArgIndex...>)
	{
		return (TRet)((Lambda)(std::forward<TArgs>(Args)..., std::get<ArgIndex>(Args)...));
	}
};

template<bool IsConst, class T, class TRet, class ...TArgs>
class SPDelegate;

template<bool IsConst, class T, class TRet, class ...TArgs, class ...TArgs2>
class SPDelegate<IsConst, T, TRet(TArgs...), TArgs2...> : public IDelegate<TRet, TArgs...>, private IDelegatesInternal
{
public:
	using Function = typename IDelegatesInternal::MemberFunction<IsConst, T, TRet, TArgs..., TArgs2...>::Type;

	SPDelegate(std::shared_ptr<T> Object, Function Executer, TArgs2&&... Args)
		: Object(Object)
		, Executer(Executer)
		, Args(std::forward<TArgs2>(Args)...)
	{
	}

	SPDelegate(std::shared_ptr<T> Object, Function Executer, const std::tuple<TArgs2...>& Args)
		: Object(Object)
		, Executer(Executer)
		, Args(Args)
	{
	}

	TRet Execute(TArgs&&... Args) override final
	{
		return ExecuteInternal(std::forward<TArgs>(Args)..., std::index_sequence_for<TArgs2...>());
	}
private:
	std::weak_ptr<T> Object;
	Function Executer;
	std::tuple<TArgs2...> Args;

	template<size_t... ArgIndex>
	TRet ExecuteInternal(TArgs&&... Args, std::index_sequence<ArgsIndex...>)
	{
		if (this->Object.expired())
		{
			return TRet();
		}

		std::shared_ptr<T> Object = this->Object.lock();
		return (Object.get()->*Executer)(std::forward<TArgs>(Args)..., std::get<ArgIndex>(Args)...);
	}
};

class DelegateBase
{
public:
	constexpr DelegateBase() noexcept
	{
	}

	virtual ~DelegateBase() noexcept
	{
	}


};

template<class TRet, class ...TArgs>
class Delegate : private IDelegatesInternal
{
private:
	template<class T, class... TArgs2>
	using ConstMemberFunction = typename IDelegatesInternal::MemberFunction<true, T, TRet, TArgs..., TArgs2...>::Type;

	template<class T, class... TArgs2>
	using NonConstMemberFunction = typename IDelegatesInternal::MemberFunction<false, T, TRet, TArgs..., TArgs2...>::Type;
public:
	using DelegateType = IDelegate<TRet, TArgs...>;

	template<class T, class ...TArgs2>
	NO_DISCARD static Delegate CreateRaw(T* Object, NonConstMemberFunction<T, TArgs2...> Executer, TArgs2... Args)
	{
		Delegate Handler;
		Handler.Bind<RawDelegate<false, T, TRet(TArgs...), TArgs2...>>(Object, Executer, std::forward<TArgs2>(Args)...);
		return Handler;
	}

	template<class T, class ...TArgs2>
	NO_DISCARD static Delegate CreateRaw(T* Object, ConstMemberFunction<T, TArgs2...> Executer, TArgs2... Args)
	{
		Delegate Handler;
		Handler.Bind<RawDelegate<true, T, TRet(TArgs...), TArgs2...>>(Object, Executer, std::forward<TArgs2>(Args)...);
		return Handler;
	}

	template<class T, class ...TArgs2>
	NO_DISCARD static Delegate CreateStatic(TRet(*Executer)(TArgs..., TArgs2...), TArgs2... Args)
	{
		Delegate Handler;
		Handler.Bind<StaticDelegate<TRet(TArgs...), TArgs2...>>(Executer, std::forward<TArgs2>(Args)...);
		return Handler;
	}

	template<class T, class ...TArgs2>
	NO_DISCARD static Delegate CreateSP(const std::shared_ptr<T>& Object, NonConstMemberFunction<T, TArgs2...> Executer, TArgs2... Args)
	{
		Delegate Handler;
		Handler.Bind<SPDelegate<false, T, TRet(TArgs...), TArgs2...>>(Object, Executer, std::forward<TArgs2>(Args)...);
		return Handler;
	}

	template<class T, class ...TArgs2>
	NO_DISCARD static Delegate CreateSP(const std::shared_ptr<T>& Object, ConstMemberFunction<T, TArgs2...> Executer, TArgs2... Args)
	{
		Delegate Handler;
		Handler.Bind<SPDelegate<true, T, TRet(TArgs...), TArgs2...>>(Object, Executer, std::forward<TArgs2>(Args)...);
		return Handler;
	}

	template<class TLambda, class ...TArgs2>
	NO_DISCARD static Delegate CreateLambda(TLambda&& Lambda, TArgs2... Args)
	{
		Delegate Handler;
		Handler.Bind<LambdaDelegate<TLambda, TRet(TArgs...), TArgs2...>>(std::forward<TLambda>(Lambda), std::forward<TArgs2>(Args)...);
		return Handler;
	}

	template<class T, class... TArgs2>
	void BindRaw(T* Object, NonConstMemberFunction<T, TArgs2...> Executer, TArgs2&&... Args)
	{
		static_assert(!std::is_const<T>::value, "Cannot Bind a non-const Executer on a const Object!");
		*this = CreateRaw<T, TArgs2...>(Object, Executer, std::forward<TArgs2>(Args)...);
	}

	template<class T, class... TArgs2>
	void BindRaw(T* Object, ConstMemberFunction<T, TArgs...> Executer, TArgs2&&... Args)
	{
		*this = CreateRaw<T, TArgs2...>(Object, Executer, std::forward<TArgs2>(Args)...);
	}

	template<class ...TArgs2>
	void BindStatic(TRet(*Executer)(TArgs..., TArgs2...), TArgs2&&... Args)
	{
		*this = CreateStatic<TArgs2...>(Executer, std::forward<TArgs2>(Args)...);
	}

	template<class TLambda, class ...TArgs2>
	void BindLambda(TLambda&& Lambda, TArgs2&&... Args)
	{
		*this = CreateLambda<TLambda, TArgs2...>(std::forward<TLambda>(Lambda), std::forward<TArgs2>(Args)...);
	}

	template<class T, class ...TArgs2>
	void BindSP(std::shared_ptr<T> Object, NonConstMemberFunction<T, TArgs2...> Executer, TArgs2&&... Args)
	{
		static_assert(!std::is_const<T>::value, "Cannot Bind a non-const Executer on a const Object!");
		*this = CreateSP<T, TArgs2...>(Object, Executer, std::forward<TArgs2>(Args)...);
	}

	template<class T, class ...TArgs2>
	void BindSP(std::shared_ptr<T> Object, ConstMemberFunction<T, TArgs2...> Executer, TArgs2&&... Args)
	{
		*this = CreateSP<T, TArgs2...>(Object, Executer, std::forward<TArgs2>(Args)...);
	}

	bool HasBound() const
	{
		return (Implementation);
	}

	TRet Execute(TArgs... Args) const
	{
		assert(Implementation);
		Implementation->Execute(std::forward<TArgs>(Args)...);
	}

	TRet ExecuteIfBound(TArgs... Args)
	{
		if (HasBound())
		{
			Implementation->Execute(std::forward<TArgs>(Args)...);
		}
	}
private:
	template<class T, class... TArgs>
	void Bind(TArgs&&... Args)
	{
		Implementation.reset();
		Implementation = std::make_unique<T>(std::forward<TArgs>(Args)...);
	}

	std::unique_ptr<DelegateType> Implementation;
};
