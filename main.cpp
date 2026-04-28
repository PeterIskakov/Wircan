#include <iostream>
#include <span>
#include <filesystem>
#include <optional>

import buildsys;

int main(int argc, char* argv[]) {
	if (argc == 1) {
		std::cout << "No arguments given! Use 'wrican init' to create a project or 'wircan build' to build it" << std::endl;
		return 0;
	}
	BuildSystem app{};
	app.run(argc, argv);
}
