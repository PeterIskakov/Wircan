module;

#include <span>
#include <string>
#include <filesystem>
#include <iostream>
#include <cstdlib>

export module buildsys;

import utils;

namespace fs = std::filesystem;

bool isCppExtension(const std::string& ext) {
	return ext == ".cpp" || ext == ".ixx" || ext == ".cppm" || ext == ".cxx" || ext == ".c++" || ext == ".c";
}

bool runCommand(const std::string& cmd) {
	int ret = std::system(cmd.c_str());
//#ifdef _WIN32
//	int code = ret;
//#else
//	int code = WIFEXITED(ret) ? WEXITSTATUS(ret) : -1;
//#endif
	return ret == 0;
}

struct BuildProperties {
	std::string name = "MyProject";
	std::string compiler = "clang";
	std::string flags = "-MMD -std=c++20";
	fs::path sourceDir = fs::current_path() / "src";
	fs::path includeDir = fs::current_path() / "src";
	fs::path buildDir = fs::current_path() / "build";
	
	IniFile toIni() const {
		IniFile ini = {};
		ini.set(IniFile::DEFAULT_GROUP, "name", name);
		ini.set("building", "compiler", compiler);
		ini.set("building", "flags", flags);
		ini.set("directories", "source", sourceDir.lexically_relative(fs::current_path()).generic_string());
		ini.set("directories", "include", includeDir.lexically_relative(fs::current_path()).generic_string());
		ini.set("directories", "build", buildDir.lexically_relative(fs::current_path()).generic_string());
		return ini;
	}

	void fromIni(const IniFile& ini) {
		name = ini.getValue(IniFile::DEFAULT_GROUP, "name");
		compiler = ini.getValue("building", "compiler");
		flags = ini.getValue("building", "flags");
		sourceDir = { ini.getValue("directories", "source") };
		includeDir = { ini.getValue("directories", "include") };
		buildDir = { ini.getValue("directories", "build") };
	}
};

export class BuildSystem {
private:
	void generateProject() {
		fs::path iniPath = fs::current_path() / "wircan.ini";
		if (fs::exists(iniPath)) {
			std::cout << "A wircan.ini already exists in this directory!\n";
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

		IniFile ini = props.toIni();
		if (ini.saveTo(iniPath)) {
			fs::create_directories(props.sourceDir); 
			fs::create_directories(props.includeDir);
			std::cout << "Project successfully initialized!\n";
		}
		else {
			std::cout << "Something went wrong during project initialization!\n";
		}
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
		std::optional<IniFile> file = IniFile::loadFrom(fs::current_path() / "wircan.ini");
		if (!file.has_value()) {
			std::cout << "No valid wircan.ini in this directory!\n";
			return;
		}
		IniFile ini = file.value();

		BuildProperties props = {};
		props.fromIni(ini);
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
