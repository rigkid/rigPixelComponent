#pragma once

/**
 * @file
 * @brief Per-MEcs registry of side-format import/export codecs for pixel sessions.
 * @details Pixel session / codec packs register handlers in setup().
 * PixelDoc dispatches by file extension. Not an ECS Update/Draw system and
 * not a `.rig` document codec - those stay on the ECS Update/Draw table and
 * rigProject.
 */

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "PixelFormatDoc.h"

namespace rigkit {

class MEcs;

namespace pixel {

/** @brief Options for PixelDoc::exportFile that travel with the format codec. */
struct FormatExportOptions {};

/** @brief Inputs a format importer needs from the live pixel session. */
struct FormatImportContext {};

/**
 * @brief Result of a successful format import before PixelDoc commits layers.
 * @details clearExisting matches replace-document imports (PSD).
 */
struct FormatImportResult {
	bool ok = false;
	bool clearExisting = true;
};

/**
 * @brief Inputs a format exporter needs from the live pixel session.
 * @details PDF codecs read page / profile fields and may place a temp sheet on
 * `ecs`. Still codecs only need FormatDoc::present.
 */
struct FormatExportContext {
	FormatExportOptions exportOptions;
	float pageWidth = 0.f;
	float pageHeight = 0.f;
	std::string pdfX;
	std::string outputCondition;
	std::string untaggedRgbProfile;
	std::string renderingIntent;
	std::string outputProfilePath;
	std::string untaggedRgbProfilePath;
	MEcs* ecs = nullptr;
};

/**
 * @brief One side-format codec (PNG / PSD / PDF, ...).
 * @details importFn fills FormatDoc. exportFn may be empty for import-only.
 * Snapshot flags tell PixelDoc whether to fill present, layers, and/or render
 * before calling exportFn.
 */
struct PixelFormatCodec {
	std::string label;
	std::vector<std::string> extensions;
	bool exportNeedsPresent = true;
	bool exportNeedsLayers = false;
	bool exportNeedsRender = false;
	std::function<FormatImportResult(const std::string& path, const FormatImportContext& ctx,
									 FormatDoc& out)>
		importFn;
	std::function<bool(const std::string& path, const FormatDoc& doc,
					   const FormatExportContext& ctx)>
		exportFn;
};

/**
 * @brief Extension-keyed side-format codecs for one MEcs host.
 * @details Stored on ecs.hostCtx() so codecs survive MEcs::exchangeDocument().
 * Leaf packs call registerFormat; PixelDoc looks up by path extension.
 * Case-insensitive keys (".png").
 */
class PixelFormatRegistry {
  public:
	void registerFormat(PixelFormatCodec codec);

	const PixelFormatCodec* findImporter(const std::string& ext) const;
	const PixelFormatCodec* findExporter(const std::string& ext) const;

	bool canImport(const std::string& ext) const;
	bool canExport(const std::string& ext) const;

	std::vector<std::string> importExtensions() const;
	std::vector<std::string> exportExtensions() const;

  private:
	std::string normalizeExt(const std::string& ext) const;

	std::unordered_map<std::string, PixelFormatCodec> m_byExt;
};

/** @brief Format registry for @p ecs (created on first use). */
PixelFormatRegistry& formatRegistry(MEcs& ecs);
const PixelFormatRegistry& formatRegistry(const MEcs& ecs);

/** @brief Lowercase extension including the leading dot, or empty. */
std::string formatExtensionOf(const std::string& path);

} // namespace pixel
} // namespace rigkit
