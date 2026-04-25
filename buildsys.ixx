export module buildsys;

#include <span>

import utils;

export class BuildSystem {
public:
	BuildSystem() = default;

	void run(std::span<const char*> args) {
		const char* cmd = args[1];
		if (cmd == "init") {
			generateProject();
		}
		else if (cmd == "build") {
			buildProject();
		}
	}

private:
	void generateProject() {

	}

	void buildProject() {

	}
};