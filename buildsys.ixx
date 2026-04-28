module;

#include <span>
#include <string>
#include <filesystem>
#include <iostream>
#include <cstdlib>

#include "toml.hpp"

export module buildsys;

import utils;

namespace fs = std::filesystem;

bool isCppExtension(const std::string& ext) {
	return ext == ".cpp" || ext == ".ixx" || ext == ".cppm" || ext == ".cxx" || ext == ".c++" || ext == ".c";
}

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
	std::string flags = "-MMD -std=c++20";
	fs::path sourceDir = fs::current_path() / "src";
	fs::path includeDir = fs::current_path() / "src";
	fs::path buildDir = fs::current_path() / "build";
	
	toml::value toToml() const {
		toml::value v = toml::table{};

		v["name"] = name;

		v["building"] = toml::table{};
		v["building"]["compiler"] = compiler;
		v["building"]["flags"] = flags;

		v["directories"] = toml::table{};
		v["directories"]["source"] = sourceDir.lexically_relative(fs::current_path()).generic_string();
		v["directories"]["include"] = includeDir.lexically_relative(fs::current_path()).generic_string();
		v["directories"]["build"] = buildDir.lexically_relative(fs::current_path()).generic_string();

		return v;
	}

	void fromToml(const toml::value& data) {
		name = toml::find<std::string>(data, "name");
		compiler = toml::find<std::string>(data, "building", "compiler");
		flags = toml::find<std::string>(data, "building", "flags");
		sourceDir = fs::path{ toml::find<std::string>(data, "directories", "source") };
		includeDir = fs::path{ toml::find<std::string>(data, "directories", "include") };
		buildDir = fs::path{ toml::find<std::string>(data, "directories", "build") };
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
		fs::create_directories(props.includeDir);
		std::cout << "Project successfully initialized!\n";
	}

	void compile(const fs::path& in, const fs::path& out, const BuildProperties& props) {
		std::cout << "Compiling file: " << in.string() << '\n';
		fs::create_directories(out.parent_path());

		std::string cmd = props.compiler + ' ' + props.flags + " -c " + in.string() + " -o " + out.string();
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
			if (entry.is_regular_file() && isCppExtension(entry.path().extension().string())) {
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

		std::string cmd = props.compiler + ' ';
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
