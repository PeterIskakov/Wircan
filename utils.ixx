module;

#include <string>
#include <filesystem>
#include <fstream>
#include <optional>
#include <vector>
#include <algorithm>
#include <map>

export module utils;

namespace fs = std::filesystem;

std::string ltrim(const std::string& s) {
	auto start = std::find_if_not(s.begin(), s.end(), ::isspace);
	return std::string(start, s.end());
}

std::string rtrim(const std::string& s) {
	auto end = std::find_if_not(s.rbegin(), s.rend(), ::isspace).base();
	return std::string(s.begin(), end);
}

export std::string trim(const std::string& s) {
	return ltrim(rtrim(s));
}

export template <typename T> bool vectorContains(const std::vector<T>& vec, const T& item) {
	return std::find(vec.begin(), vec.end(), item) != vec.end();
}

export struct DependencyFile {
	std::string target;
	std::vector<std::string> dependencies;

	static std::optional<DependencyFile> parseFromFile(const fs::path& filePath) {
		std::ifstream file(filePath);
		if (!file) return std::nullopt;

		std::string content;
		{
			std::string line;
			while (std::getline(file, line)) {
				if (line.ends_with('\\')) {
					line.pop_back();
					content += line + ' ';
				}
				else {
					content += line + '\n';
				}
			}
		}

		auto findMakeColon = [](const std::string& s) -> std::size_t {
			std::size_t pos = 0;
			while ((pos = s.find(':', pos)) != std::string::npos) {
				bool isDriveLetter = pos >= 1
					&& std::isalpha((unsigned char)s[pos - 1])
					&& (pos == 1 || std::isspace((unsigned char)s[pos - 2]))
					&& pos + 1 < s.size()
					&& (s[pos + 1] == '\\' || s[pos + 1] == '/');
				if (!isDriveLetter)
					return pos;
				++pos;
			}
			return std::string::npos;
			};

		auto colon = findMakeColon(content);

		if (colon == std::string::npos) return std::nullopt;

		DependencyFile result;

		result.target = content.substr(0, colon);
		result.target = trim(result.target);

		std::istringstream dep_stream(content.substr(colon + 1));
		std::string token;
		while (dep_stream >> token) {
			result.dependencies.push_back(std::move(token));
		}

		return result;
	}
};
