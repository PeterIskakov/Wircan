export module utils;

#include <string>
#include <filesystem>
#include <fstream>
#include <optional>
#include <map>

namespace fs = std::filesystem;

std::string ltrim(const std::string& s) {
	auto start = std::find_if_not(s.begin(), s.end(), ::isspace);
	return std::string(start, s.end());
}

std::string rtrim(const std::string& s) {
	auto end = std::find_if_not(s.rbegin(), s.rend(), ::isspace).base();
	return std::string(s.begin(), end);
}

std::string trim(const std::string& s) {
	return ltrim(rtrim(s));
}

export class IniFile {
private:
	std::map<std::string, std::map<std::string, std::string>> ini;
public:
	static inline const char* DEFAULT_GROUP = "default";
	IniFile() {
		ini = {};
	}

	bool hasGroup(const std::string& group) {
		return ini.contains(group);
	}

	bool hasKey(const std::string& group, const std::string& key) {
		if (hasGroup(group)) return false;

		return ini[group].contains(key);
	}

	std::optional<std::string> getValue(const std::string& group, const std::string& key) {
		if (!hasKey(group, key)) return std::nullopt;

		return ini[group][key];
	}

	void set(const std::string& group, const std::string& key, const std::string& value) {
		ini[group][key] = value;
	}

	// Returns true if successful, false if failed to write
	bool saveTo(const fs::path& filePath) {
		std::ofstream file(filePath);
		if (!file.is_open()) return false;

		if (hasGroup(IniFile::DEFAULT_GROUP)) {
			for (auto const& [key, val] : ini[IniFile::DEFAULT_GROUP]) {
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
