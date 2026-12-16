#pragma once

#include "Core/Singleton.h"
#include "Core/Name.h"

#include <charconv>
#include <mutex>
#include <type_traits>

template<class T>
struct TCVarParser
{
	static bool Parse(std::string_view Text, T& Out)
	{
		static_assert(std::is_arithmetic_v<T>, "No parser for this ConsoleVariable type, add a TCVarParser specialization.");

		const auto Result = std::from_chars(Text.data(), Text.data() + Text.size(), Out);
		return Result.ec == std::errc{} && Result.ptr == Text.data() + Text.size();
	}
};

template<>
struct TCVarParser<bool>
{
	static bool Parse(std::string_view Text, bool& Out)
	{
		const string Lower = string(Text).lowercase();

		if (Lower == "true" || Lower == "1")
		{
			Out = true;
			return true;
		}

		if (Lower == "false" || Lower == "0")
		{
			Out = false;
			return true;
		}

		return false;
	}
};

template<>
struct TCVarParser<std::string>
{
	static bool Parse(std::string_view Text, std::string& Out)
	{
		Out.assign(Text.data(), Text.size());
		return true;
	}
};

template<class T, bool = std::is_trivially_copyable_v<T>>
class TCVarStorage
{
public:
	explicit TCVarStorage(const T& DefaultValue)
		: Value(DefaultValue)
	{
	}

	void Set(const T& InValue)
	{
		std::lock_guard Locker(Lock);
		this->Value = InValue;
	}

	T Get() const
	{
		std::lock_guard Locker(Lock);
		return Value;
	}

private:
	mutable std::mutex Lock;
	T Value;
};

template<class T>
class TCVarStorage<T, true>
{
public:
	explicit TCVarStorage(const T& DefaultValue)
		: Value(DefaultValue)
	{
	}

	void Set(const T& InValue) { this->Value.store(InValue, std::memory_order_relaxed); }
	T Get() const { return Value.load(std::memory_order_relaxed); }

private:
	std::atomic<T> Value;
};

class ConsoleVariableManager : public Singleton<ConsoleVariableManager>
{
public:
	void RegisterConsoleVariable(class IConsoleVariable* CVar);

	class IConsoleVariable* FindConsoleVariable(const Name& VarName) const;
private:
	Name GetCategory(IConsoleVariable* CVar) const;

	std::unordered_map<Name, std::unordered_map<Name, class IConsoleVariable*>> Variables;
};

class IConsoleVariable
{
public:
	IConsoleVariable(const char* Name, const char* Description);
	virtual ~IConsoleVariable() = default;

	const Name& GetName() const { return VariableName; }
	std::string_view GetDescription() const { return Description; }

	virtual bool IsBool() const { return false; }
	virtual bool IsInt() const { return false; }
	virtual bool IsUInt() const { return false; }
	virtual bool IsFloat() const { return false; }
	virtual bool IsString() const { return false; }

	bool SetFromString(std::string_view Command);
protected:
	virtual bool SetValue(std::string_view InValue) = 0;

private:
	Name VariableName;
	string Description;
};

template<class T>
class ConsoleVariable : public IConsoleVariable
{
public:
	ConsoleVariable(const char* Name, const char* Description, const T& DefaultValue)
		: IConsoleVariable(Name, Description)
		, Value(DefaultValue)
	{
	}

	void Set(const T& InValue) { this->Value.Set(InValue); }
	T Get() const { return Value.Get(); }

	bool IsBool() const override { return std::is_same_v<T, bool>; }
	bool IsInt() const override { return std::is_same_v<T, int32_t>; }
	bool IsUInt() const override { return std::is_same_v<T, uint32_t>; }
	bool IsFloat() const override { return std::is_same_v<T, float>; }
	bool IsString() const override { return std::is_same_v<T, std::string>; }

protected:
	bool SetValue(std::string_view InValue) override
	{
		T Parsed{};
		if (!TCVarParser<T>::Parse(InValue, Parsed))
		{
			return false;
		}

		this->Value.Set(Parsed);
		return true;
	}

private:
	TCVarStorage<T> Value;
};
