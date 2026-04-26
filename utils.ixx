module;

#include <string>
#include <filesystem>
#include <fstream>
#include <optional>
#include <vector>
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

export class IniFile {
private:
	std::map<std::string, std::map<std::string, std::string>> ini;
public:
	static inline const std::string DEFAULT_GROUP = "default";
	IniFile() {
		ini = {};
	}

	bool hasGroup(const std::string& group) const {
		return ini.contains(group);
	}

	bool hasKey(const std::string& group, const std::string& key) const {
		if (!hasGroup(group)) return false;
		
		return ini.at(group).contains(key);
	}

	std::string getValue(const std::string& group, const std::string& key) const {
		if (!hasKey(group, key)) return "";

		return ini.at(group).at(key);
	}

	void set(const std::string& group, const std::string& key, const std::string& value) {
		ini[group][key] = value;
	}

	// Returns true if successful, false if failed to write
	bool saveTo(const fs::path& filePath) const {
		std::ofstream file(filePath);
		if (!file.is_open()) return false;

		if (hasGroup(IniFile::DEFAULT_GROUP)) {
			for (auto const& [key, val] : ini.at(IniFile::DEFAULT_GROUP)) {
				file << key << " = " << val << '\n';
			}
		}
		
		for (auto const& [group, sub] : ini) {
			if (group == IniFile::DEFAULT_GROUP) continue;

			file << "\n[" << group << "]\n";

			for (auto const& [key, val] : sub) {
				file << key << " = " << val << '\n';
			}
		}
		file.close();
		return true;
	}

	// Designed for ini files that are exactly as I expect, if they deviate, too bad.
	static std::optional<IniFile> loadFrom(const fs::path& filePath) {
		if (!fs::exists(filePath)) return std::nullopt;
		if (!fs::is_regular_file(filePath)) return std::nullopt;

		std::ifstream file(filePath);
		if (!file.is_open()) return std::nullopt;

		IniFile result = {};
		std::string line;
		std::string curGroup(IniFile::DEFAULT_GROUP);
		while (std::getline(file, line)) {
			std::string str = trim(line);

			if (str.length() == 0) continue;

			if (str[0] == ';') {
				continue;
			}
			else if (str[0] == '[') {
				size_t pos = str.find(']');
				if (pos == std::string::npos) return std::nullopt;

				curGroup = trim(str.substr(1, pos - 1));
			}
			else {
				size_t pos = str.find_first_of('=');
				if (pos == std::string::npos) return std::nullopt;

				std::string key = trim(str.substr(0, pos));
				std::string value = trim(str.substr(pos + 1));
				result.set(curGroup, key, value);
			}
		}
		return result;
	}
};
