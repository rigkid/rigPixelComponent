#include "PixelFormatRegistry.h"

#include "ecs/MEcs.h"

#include <algorithm>
#include <cctype>

namespace rigkit {
namespace pixel {
namespace {

std::string lowerAscii(std::string s) {
	std::transform(s.begin(), s.end(), s.begin(),
				   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return s;
}

} // namespace

std::string formatExtensionOf(const std::string& path) {
	const size_t slash = path.find_last_of("/\\");
	const size_t nameStart = (slash == std::string::npos) ? 0 : slash + 1;
	const size_t dot = path.find_last_of('.');
	if (dot == std::string::npos || dot <= nameStart) {
		return {};
	}
	return lowerAscii(path.substr(dot));
}

std::string PixelFormatRegistry::normalizeExt(const std::string& ext) const {
	if (ext.empty()) {
		return {};
	}
	std::string out = lowerAscii(ext);
	if (out.front() != '.') {
		out.insert(out.begin(), '.');
	}
	return out;
}

void PixelFormatRegistry::registerFormat(PixelFormatCodec codec) {
	for (std::string& e : codec.extensions) {
		e = normalizeExt(e);
	}
	for (const std::string& e : codec.extensions) {
		if (e.empty()) {
			continue;
		}
		m_byExt[e] = codec;
	}
}

const PixelFormatCodec* PixelFormatRegistry::findImporter(const std::string& ext) const {
	const auto it = m_byExt.find(normalizeExt(ext));
	if (it == m_byExt.end() || !it->second.importFn) {
		return nullptr;
	}
	return &it->second;
}

const PixelFormatCodec* PixelFormatRegistry::findExporter(const std::string& ext) const {
	const auto it = m_byExt.find(normalizeExt(ext));
	if (it == m_byExt.end() || !it->second.exportFn) {
		return nullptr;
	}
	return &it->second;
}

bool PixelFormatRegistry::canImport(const std::string& ext) const {
	return findImporter(ext) != nullptr;
}

bool PixelFormatRegistry::canExport(const std::string& ext) const {
	return findExporter(ext) != nullptr;
}

std::vector<std::string> PixelFormatRegistry::importExtensions() const {
	std::vector<std::string> out;
	out.reserve(m_byExt.size());
	for (const auto& [ext, codec] : m_byExt) {
		if (codec.importFn) {
			out.push_back(ext);
		}
	}
	std::sort(out.begin(), out.end());
	out.erase(std::unique(out.begin(), out.end()), out.end());
	return out;
}

std::vector<std::string> PixelFormatRegistry::exportExtensions() const {
	std::vector<std::string> out;
	out.reserve(m_byExt.size());
	for (const auto& [ext, codec] : m_byExt) {
		if (codec.exportFn) {
			out.push_back(ext);
		}
	}
	std::sort(out.begin(), out.end());
	out.erase(std::unique(out.begin(), out.end()), out.end());
	return out;
}

PixelFormatRegistry& formatRegistry(MEcs& ecs) {
	return ecs.hostCtx().emplace<PixelFormatRegistry>();
}

const PixelFormatRegistry& formatRegistry(const MEcs& ecs) {
	return const_cast<MEcs&>(ecs).hostCtx().emplace<PixelFormatRegistry>();
}

} // namespace pixel
} // namespace rigkit
