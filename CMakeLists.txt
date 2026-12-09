file(READ "${CMAKE_CURRENT_LIST_DIR}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${PACK_JSON}" name)

if(NOT TARGET rigComponent)
	if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
		set(_rigComponent_dir "${RIGKIT_ROOT}/packs/rigComponent")
	else()
		set(_rigComponent_dir "${CMAKE_SOURCE_DIR}/packs/rigComponent")
	endif()
	if(EXISTS "${_rigComponent_dir}/CMakeLists.txt")
		add_subdirectory("${_rigComponent_dir}" "${CMAKE_BINARY_DIR}/packs/rigComponent")
	endif()
endif()

add_library(${PACK_NAME} STATIC
	src/rigPixelComponent.cpp
	src/rigPixelComponent.h
	src/BrushDefaults.cpp
	src/BrushDefaults.h
	src/CPixelAdjustment.h
	src/CPixelBrush.h
	src/CPixelCanvas.h
	src/CPixelColorSelect.h
	src/CPixelEffectChain.cpp
	src/CPixelEffectChain.h
	src/CPixelLayer.h
	src/CPixelLayerEffects.h
	src/CPixelMapOutput.h
	src/CPixelMaskPath.h
	src/CPixelPages.h
	src/CPixelRaster.h
	src/CPixelRegion.h
	src/CPixelSelection.h
	src/CPixelWarpGrid.h
	src/PixelEffectRegistry.cpp
	src/PixelEffectRegistry.h
	src/PixelFormatDoc.h
	src/PixelFormatRegistry.cpp
	src/PixelFormatRegistry.h
	src/PixelWarpGrid.cpp
	src/PixelWarpGrid.h
)
target_link_libraries(${PACK_NAME} PUBLIC rigkit)
if(TARGET rigComponent)
	target_link_libraries(${PACK_NAME} PUBLIC rigComponent)
endif()
target_include_directories(${PACK_NAME} PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/src>
)

message(STATUS "Configured pack: ${PACK_NAME} (pixel data-only)")