file(READ "${CMAKE_CURRENT_LIST_DIR}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${PACK_JSON}" name)

foreach(_dep IN ITEMS rigComponent rigColorspace)
	if(NOT TARGET ${_dep})
		if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
			set(_dir "${RIGKIT_ROOT}/packs/${_dep}")
		else()
			set(_dir "${CMAKE_SOURCE_DIR}/packs/${_dep}")
		endif()
		if(EXISTS "${_dir}/CMakeLists.txt")
			add_subdirectory("${_dir}" "${CMAKE_BINARY_DIR}/packs/${_dep}")
		endif()
	endif()
endforeach()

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
foreach(_dep IN ITEMS rigComponent rigColorspace)
	if(TARGET ${_dep})
		target_link_libraries(${PACK_NAME} PUBLIC ${_dep})
	endif()
endforeach()
target_include_directories(${PACK_NAME} PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/src>
)

message(STATUS "Configured pack: ${PACK_NAME} (pixel data-only)")