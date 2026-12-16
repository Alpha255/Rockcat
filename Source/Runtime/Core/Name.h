#pragma once

#include "Core/String.h"
#include "Core/Cereal.h"

class Name
{
public:
	Name() = default;

	Name(const char* InValue)
		: ValueView(InValue)
	{
	}

	Name(std::string_view InValue)
		: ValueView(InValue)
	{
	}

	Name(const string& InValue)
		: Value(InValue)
		, ValueView(this->Value)
	{
	}

	Name(string&& InValue) noexcept
		: Value(std::move(InValue))
		, ValueView(this->Value)
	{
	}

	Name(const Name& Other)
		: Value(Other.Value)
		, ValueView(Other.ValueView)
	{
	}

	Name(Name&& Other) noexcept
		: Value(std::move(Other.Value))
		, ValueView(std::move(Other.ValueView))
	{
	}

	bool operator==(const Name& Other) const
	{
		return _stricmp(ValueView.data(), Other.ValueView.data()) == 0;
	}

	inline bool operator!=(const Name& Other) const
	{
		return _stricmp(ValueView.data(), Other.ValueView.data()) != 0;
	}

	inline Name& operator=(const Name& Other)
	{
		Value = Other.Value;
		ValueView = Other.ValueView;
		return *this;
	}

	inline Name& operator=(Name&& Other) noexcept
	{
		Value = std::move(Other.Value);
		ValueView = std::move(Other.ValueView);
		return *this;
	}

	inline std::string_view Get() const { return ValueView; }

	inline void Set(std::string_view InValue) { ValueView = InValue; }

	inline void Set(const char* InValue) { ValueView = InValue; }

	inline void Set(const string& InValue) 
	{
		this->Value = InValue;
		ValueView = this->Value;
	}

	inline void Set(string&& InValue) 
	{
		this->Value = std::move(InValue);
		ValueView = this->Value;
	}

	template<class Archive>
	void serialize(Archive& Ar)
	{
		if constexpr (Archive::is_saving::value)
		{
			if (Value.empty())
			{
				Value = std::move(string(ValueView));
			}
		}

		Ar(
			CEREAL_NVP(Value)
		);

		ValueView = Value;
	}

private:
	string Value;
	std::string_view ValueView;
};

namespace std
{
	template<>
	struct hash<Name>
	{
		size_t operator()(const Name& InName) const noexcept
		{
			auto lowercaseName = ::string(InName.Get()).lowercase();
			return hash<std::string>{}(lowercaseName);
		}
	};
}
