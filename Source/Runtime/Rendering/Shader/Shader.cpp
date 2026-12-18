#include "Rendering/Shader/Shader.h"
#include "Rendering/RHI/RHIDevice.h"

ShaderBinary::ShaderBinary(const Shader& InShader, ERHIDeviceType DeviceType, ShaderBlob& Blob)
	: BaseClass(GetPath(InShader, DeviceType))
	, DeviceType(DeviceType)
	, ShaderLastWriteTime(InShader.GetLastWriteTime())
	, Blob(std::move(Blob))
{
	Save(true);
}

std::filesystem::path ShaderBinary::GetPath(const Shader& InShader, ERHIDeviceType DeviceType)
{
	const std::filesystem::path RelativePath = std::filesystem::relative(InShader.GetPath(), Paths::ShaderPath()).parent_path();
	return Paths::ShaderBinaryPath() / 
		RelativePath / 
		std::string(string::printf("%s_%s_%llu.json", InShader.GetStem().c_str(), RHIDevice::GetName(DeviceType), std::hash<Shader>()(InShader)));
}

size_t Shader::GetHash() const
{
	size_t Hash = std::hash<Shader>()(*this);
	return IsReady() ? ComputeHash(Hash, CachedRHI.get()) : Hash;
}

uint32_t Shader::RegisterVariable(ShaderVariable&& Variable)
{
	uint32_t Index = static_cast<uint32_t>(Variables.size());
	Variables.emplace_back(std::forward<ShaderVariable>(Variable));
	return Index;
}

const RHIShader* Shader::GetRHI(const RHIDevice& Device)
{
	if (CachedBinary)
	{
		if (CachedBinary->GetBlob().IsValid())
		{
			RHIShaderDesc Desc;
			Desc.SetName(GetStem())
				.SetStage(GetStage())
				.SetShaderBinary(CachedBinary.get());

			CachedRHI = Device.CreateShader(Desc);

			CachedBinary->ResetBlob();

			SetStatus(Asset::EStatus::Ready);
		}

		return CachedRHI.get();
	}

	return GetFallback(Device);
}

void Shader::SetBlob(ShaderBlob& Blob, ERHIDeviceType DeviceType)
{
	if (CachedBinary)
	{
#if _DEBUG
		if (CachedBinary->GetDeviceType() != DeviceType)
		{
			CachedBinary = std::make_shared<ShaderBinary>(*this, DeviceType, Blob);
			return;
		}
#endif
		CachedBinary->SetBlob(Blob, GetLastWriteTime());
		SetStatus(Asset::EStatus::Loading);
	}
	else
	{
		CachedBinary = std::make_shared<ShaderBinary>(*this, DeviceType, Blob);
	}
}

const RHIShader* Shader::GetFallback(const RHIDevice&) const
{
	return nullptr;
}
