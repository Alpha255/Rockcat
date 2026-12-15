#pragma once

#include "Core/Definitions.h"

#include <algorithm>
#include <cctype>

class AssetLoader
{
public:
	AssetLoader(std::vector<std::string_view>&& SupportedFormats)
		: m_SupportedFormats(std::move(SupportedFormats))
	{
	}

	inline bool IsSupportedFormat(std::string_view Extension) const
	{
		return std::any_of(m_SupportedFormats.begin(), m_SupportedFormats.end(), [Extension](const std::string_view& Ext) {
			if (Ext.size() != Extension.size())
			{
				return false;
			}

			return std::equal(Ext.begin(), Ext.end(), Extension.begin(), [](const char Left, const char Right) {
				return std::tolower(static_cast<unsigned char>(Left)) == std::tolower(static_cast<unsigned char>(Right));
			});
		});
	}

	virtual bool Load(class Asset& Target) = 0;
protected:
	friend class AssetDatabase;

	virtual std::shared_ptr<class Asset> CreateAsset(const std::filesystem::path& Path) = 0;
private:
	std::vector<std::string_view> m_SupportedFormats;
};
