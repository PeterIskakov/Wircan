module;

#include <span>
#include <string>
#include <filesystem>
#include <algorithm>
#include <iostream>
#include <cstdlib>
#include <vector>

#include "toml.hpp"

export module buildsys;

import utils;

namespace fs = std::filesystem;

bool runCommand(const std::string& cmd) {
	int ret = std::system(cmd.c_str());
#ifdef _WIN32
	int code = ret;
#else
	int code = WIFEXITED(ret) ? WEXITSTATUS(ret) : -1;
#endif
	return ret == 0;
}

struct BuildProperties {
	std::string name = "MyProject";

	std::string compiler = "clang";
	std::string standard = "c++20";
	std::string compilerFlags = "";
	std::vector<std::string> fileTypes = { ".cpp", ".c", ".cc", ".cxx", ".ixx", ".cppm", ".mxx", ".ccm" };

	fs::path sourceDir = fs::current_path() / "src";
	fs::path buildDir = fs::current_path() / "build";
	std::vector<fs::path> includeDirs = {};
	std::vector<fs::path> libDirs = {};

	std::string linkerFlags = "";
	std::vector<std::string> libs = {};
	
	toml::value toToml() const {
		toml::value v = toml::table{};

		v["name"] = name;

		v["building"] = toml::table{};
		v["building"]["compiler"] = compiler;
		v["building"]["standard"] = standard;
		v["building"]["flags"] = compilerFlags;
		v["building"]["extensions"] = fileTypes;

		v["directories"] = toml::table{};
		v["directories"]["source"] = sourceDir.lexically_relative(fs::current_path()).generic_string();
		v["directories"]["build"] = buildDir.lexically_relative(fs::current_path()).generic_string();

		toml::array includeDirsArray;
		for (const fs::path& dir : includeDirs)
			includeDirsArray.push_back(dir.lexically_relative(fs::current_path()).generic_string());
		v["directories"]["includes"] = includeDirsArray;

		toml::array libDirsArray;
		for (const fs::path& dir : libDirs)
			libDirsArray.push_back(dir.lexically_relative(fs::current_path()).generic_string());
		v["directories"]["libraries"] = libDirsArray;

		v["linking"] = toml::table{};
		v["linking"]["flags"] = linkerFlags;
		v["linking"]["libraries"] = libs;

		return v;
	}

	void fromToml(const toml::value& data) {
		name = toml::find<std::string>(data, "name");

		compiler = toml::find<std::string>(data, "building", "compiler");
		standard = toml::find<std::string>(data, "building", "standard");
		compilerFlags = toml::find<std::string>(data, "building", "flags");
		fileTypes = toml::find<std::vector<std::string>>(data, "building", "extensions");

		sourceDir = fs::path{ toml::find<std::string>(data, "directories", "source") };
		buildDir = fs::path{ toml::find<std::string>(data, "directories", "build") };
		includeDirs = {};
		for (const std::string& dir : toml::find<std::vector<std::string>>(data, "directories", "includes"))
			includeDirs.push_back(fs::path{ dir });
		libDirs = {};
		for (const std::string& dir : toml::find<std::vector<std::string>>(data, "directories", "libraries"))
			libDirs.push_back(fs::path{ dir });

		linkerFlags = toml::find<std::string>(data, "linking", "flags");
		libs = toml::find<std::vector<std::string>>(data, "linking", "libraries");
	}
};

export class BuildSystem {
private:
	void generateProject() {
		fs::path tomlPath = fs::current_path() / "wircan.toml";
		if (fs::exists(tomlPath)) {
			std::cout << "A wircan.toml already exists in this directory!\n";
			return;
		}

		BuildProperties props = {};
		std::string input;
		std::cout << "Project name [MyProject]: ";
		std::getline(std::cin, input);
		std::string trimmed = trim(input);
		if (trimmed != "") {
			props.name = trimmed;
		}

		toml::value data = props.toToml();
		std::ofstream file(tomlPath);
		if (!file.is_open()) {
			std::cout << "Something went wrong during project initialization!\n";
		}
		file << data;
		fs::create_directories(props.sourceDir);
		std::cout << "Project successfully initialized!\n";
	}

	void compile(const fs::path& in, const fs::path& out, const BuildProperties& props) {
		std::cout << "Compiling file: " << in.string() << '\n';
		fs::create_directories(out.parent_path());

		std::string includes = "";
		for (const fs::path& inc : props.includeDirs) {
			includes += " -I" + inc.string();
		}

		std::string cmd = props.compiler + " -MMD -std=" + props.standard + ' ' + props.compilerFlags + includes + " -c " + in.string() + " -o " + out.string();
		std::cout << "Running: " << cmd << '\n';
		if (!runCommand(cmd)) {
			std::cout << "Error compiling file: " << in.string() << '\n';
			return;
		}
	}

	void buildProject() {
		toml::value data;
		try {
			data = toml::parse(fs::current_path() / "wircan.toml");
		}
		catch (const std::runtime_error& e) {
			std::cout << "Could not load wircan.toml:\n";
			std::cout << e.what() << '\n';
			return;
		}

		BuildProperties props = {};
		props.fromToml(data);

		fs::create_directories(props.buildDir);
		
		bool modified = false;
		for (const fs::directory_entry& entry : fs::recursive_directory_iterator(props.sourceDir)) {
			if (entry.is_regular_file()) {
				if (!vectorContains(props.fileTypes, entry.path().extension().string())) continue;

				fs::path oPath = fs::current_path() / props.buildDir / entry.path().lexically_relative(props.sourceDir);
				oPath.replace_extension(".o");
				if (!fs::exists(oPath)) {
					compile(entry.path(), oPath, props);
					modified = true;
					continue;
				}

				fs::path dPath = oPath;
				dPath.replace_extension(".d");
				std::optional<DependencyFile> deps = DependencyFile::parseFromFile(dPath);
				if (!deps.has_value()) {
					compile(entry.path(), oPath, props);
					modified = true;
					continue;
				}

				DependencyFile d = deps.value();
				fs::file_time_type t = fs::last_write_time(oPath);
				bool skip = true;
				for (const std::string& s : d.dependencies) {
					fs::path p{ s };

					if (t < fs::last_write_time(p)) {
						skip = false;
						break;
					}
				}

				if (!skip) {
					compile(entry.path(), oPath, props);
					modified = true;
				}
			}
		}

		if (fs::exists(props.name) && !modified) {
			std::cout << "Current build is up to date!\n";
			return;
		}

		std::string cmd = props.compiler + ' ' + props.linkerFlags + ' ';

		for (const fs::path& lib : props.libDirs) {
			cmd += "-L" + lib.string() + ' ';
		}

		for (const std::string& lib : props.libs) {
			cmd += "-l" + lib + ' ';
		}

		for (const fs::directory_entry& entry : fs::recursive_directory_iterator(props.buildDir)) {
			if (entry.is_regular_file() && entry.path().extension() == ".o") {
				cmd += entry.path().string() + ' ';
			}
		}
		cmd += "-o " + props.name;
		std::cout << "Linking: " << cmd << '\n';
		if (!runCommand(cmd)) {
			std::cout << "Error linking files!\n";
		}
		else {
			std::cout << "Build completed!\n";
		}
	}

public:
	BuildSystem() = default;

	void run(const std::string& action) {
		std::string cmd = trim(action);

		if (cmd == "init") {
			generateProject();
		}
		else if (cmd == "build") {
			buildProject();
		}
		else {
			std::cout << "Invalid argument: " << cmd << '\n';
		}
	}
};
