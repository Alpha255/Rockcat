file(GLOB_RECURSE FileList ${RockCatRootPath}/Source/RHI/D3D12/**)

AutoSetSourceFileFilters(
    BasePath ${RockCatRootPath}/Source/RHI/D3D12
    SourceFileList ${FileList})

AddPrivateIncludeDirectories()
AddPrivateDefinitions()

include_directories(
    ${RockCatRootPath}/Submodules
    ${RockCatRootPath}/Submodules/spdlog/include
    ${RockCatRootPath}/Submodules/cereal/include)

add_library(D3D12RHI STATIC ${FileList})

set_target_properties(D3D12RHI PROPERTIES
    FOLDER "RHI")

target_link_libraries(D3D12RHI PRIVATE Core Runtime)
