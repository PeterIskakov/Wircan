module;

#include <span>
#include <string>
#include <filesystem>
#include <iostream>

export module buildsys;

import utils;

namespace fs = std::filesystem;

struct BuildProperties {
	std::string name = "MyProject";
	std::string compiler = "clang";
	std::string flags = "-std=c++20";
	fs::path sourceDir = fs::current_path() / "src";
	fs::path includeDir = fs::current_path() / "src";
	
	IniFile toIni() const {
		IniFile ini = {};
		ini.set(IniFile::DEFAULT_GROUP, "name", name);
		ini.set("building", "compiler", compiler);
		ini.set("building", "flags", flags);
		ini.set("directories", "source", sourceDir.lexically_relative(fs::current_path()).generic_string());
		ini.set("directories", "include", includeDir.lexically_relative(fs::current_path()).generic_string());
		return ini;
	}

	void fromIni(IniFile ini) {
		name = ini.getValue(IniFile::DEFAULT_GROUP, "name");
		compiler = ini.getValue("building", "compiler");
		flags = ini.getValue("building", "flags");
		sourceDir = { ini.getValue("directories", "source") };
		includeDir = { ini.getValue("directories", "include") };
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

	void buildProject() {
		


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