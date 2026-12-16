#pragma once

#include "Core/Cereal.h"
#include "Core/String.h"
#include "Asset/AssetData.h"

class File
{
public:
	File(const std::filesystem::path& Path)
		: Path(Path)
		, FileName(std::move(Path.filename().string()))
		, Stem(std::move(Path.stem().string()))
		, Extension(std::move(Path.extension().string()))
		, LastWriteTime(GetLastWriteTime(this->Path))
	{
	}

	File(std::filesystem::path&& Path)
		: Path(std::move(Path))
		, FileName(std::move(this->Path.filename().string()))
		, Stem(std::move(this->Path.stem().string()))
		, Extension(std::move(this->Path.extension().string()))
		, LastWriteTime(GetLastWriteTime(this->Path))
	{
	}

	virtual ~File() = default;

	inline const std::filesystem::path& GetPath() const { return Path; }
	inline const string& GetName() const { return FileName; }
	inline const string& GetStem() const { return Stem; }
	inline const string& GetExtension() const { return Extension; }
	inline std::time_t GetLastWriteTime() const
	{
		LastWriteTime = GetLastWriteTime(Path);
		return LastWriteTime;
	}

	inline std::shared_ptr<DataBlock> ReadTextData() const
	{
		return ReadData(std::ios_base::in);
	}
	inline std::shared_ptr<DataBlock> ReadBinaryData() const
	{
		return ReadData(std::ios_base::in | std::ios_base::binary);
	}

	virtual bool IsDirty() const
	{
		std::time_t PreviousWriteTime = this->LastWriteTime;
		GetLastWriteTime();
		return this->LastWriteTime != PreviousWriteTime;
	}

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(LastWriteTime)
		);
	}

	static std::time_t GetLastWriteTime(const std::filesystem::path& Path)
	{
		if (std::filesystem::exists(Path))
		{
			auto LastWriteTimeDuration = std::filesystem::last_write_time(Path).time_since_epoch();
			auto SysTimepoint = std::chrono::system_clock::time_point(std::chrono::duration_cast<std::chrono::system_clock::duration>(LastWriteTimeDuration));
			return std::chrono::system_clock::to_time_t(SysTimepoint);
		}
		return 0;
	}

	static size_t GetSize(const std::filesystem::path& Path)
	{
		if (std::filesystem::exists(Path))
		{
			return std::filesystem::file_size(Path);
		}
		return 0u;
	}
protected:
	template<class T>
	inline void SetPath(T&& Path)
	{
		this->Path = std::forward<T>(Path);
	}

	static void SetLastWriteTime(const std::filesystem::path& Path, const std::chrono::system_clock::time_point& Timepoint = std::chrono::system_clock::from_time_t(0))
	{
		if (std::filesystem::exists(Path))
		{
			if (Timepoint.time_since_epoch().count() == 0)
			{
				std::filesystem::last_write_time(Path, std::filesystem::file_time_type::clock::now());
			}
			else
			{
#if _HAS_CXX20
				auto LastWriteTimeDuration = std::chrono::clock_cast<std::filesystem::file_time_type::clock>(Timepoint);
#else
				constexpr auto EpochOffset = std::chrono::seconds(11644473600L);
				auto LastWriteTimeDuration = std::chrono::duration_cast<std::filesystem::file_time_type::duration>(Timepoint.time_since_epoch()) + EpochOffset;
#endif
				auto FileTimepoint = std::filesystem::file_time_type::time_point(LastWriteTimeDuration);
				std::filesystem::last_write_time(Path, FileTimepoint);
			}
		}
	}

	void SetLastWriteTime(const std::chrono::system_clock::time_point& Timepoint = std::chrono::system_clock::from_time_t(0))
	{
		if (Timepoint.time_since_epoch().count() == 0)
		{
			auto Duration = std::filesystem::file_time_type::clock::now().time_since_epoch();
			auto SysTimepoint = std::chrono::system_clock::time_point(std::chrono::duration_cast<std::chrono::system_clock::duration>(Duration));
			LastWriteTime = std::chrono::system_clock::to_time_t(SysTimepoint);
		}
		else
		{
			LastWriteTime = std::chrono::system_clock::to_time_t(Timepoint);
		}
	}

	std::shared_ptr<DataBlock> ReadData(std::ios_base::openmode Mode) const
	{
		if (!std::filesystem::exists(GetPath()))
		{
			return nullptr;
		}

		auto Block = std::make_shared<DataBlock>(std::filesystem::file_size(GetPath()));
		std::ifstream FileStream(GetPath(), Mode);
		assert(FileStream.is_open());
		FileStream.read(reinterpret_cast<char*>(Block->Data.get()), Block->Size);
		FileStream.close();

		return Block;
	}
private:
	std::filesystem::path Path; /// Notice the order of the members

	string FileName;
	string Stem;
	string Extension;

	mutable std::time_t LastWriteTime = 0u;
};
