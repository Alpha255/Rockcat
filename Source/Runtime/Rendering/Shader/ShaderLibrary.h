#pragma once

#include "Core/Singleton.h"
#include "Asset/ShaderCompiler.h"

namespace filewatch
{
	template<class T> class FileWatch;
};

class ShaderLibrary : public IService<ShaderLibrary>
{
public:
	virtual void Initialize() override final;
	virtual void Finalize() override final;

	inline void RegisterActiveCompiler(ERHIDeviceType DeviceType)
	{
		ActiveCompilers.insert(DeviceType);
	}

	void Compile(Shader& InShader, ERHIDeviceType DeviceType);
	void QueueCompile(Shader& InShader, ERHIDeviceType DeviceType);
protected:
private:
	using LinkedShaders = std::unordered_set<Shader*>;

	bool RegisterCompileTask(size_t Hash);
	void DeregisterCompileTask(size_t Hash);

	void OnShaderFileModified(const std::filesystem::path& Path);

	void RegisterShader(Shader& InShader);

	std::unordered_set<std::filesystem::path> ParseIncludeFiles(const Shader& InShader);

	inline IShaderCompiler* GetCompiler(ERHIDeviceType DeviceType) { return Compilers[DeviceType].get(); }

	std::unordered_set<size_t> CompilingTasks;
	std::unordered_set<ERHIDeviceType> ActiveCompilers;
	Array<std::unique_ptr<IShaderCompiler>, ERHIDeviceType> Compilers;
	std::shared_ptr<filewatch::FileWatch<std::string>> ShaderFileWatch;
	std::unordered_map<std::filesystem::path, LinkedShaders> HeaderFileInfos;
	std::unordered_map<std::filesystem::path, Shader*> Shaders;

	std::mutex CompileTaskLock;
	std::mutex ShaderLock;
};