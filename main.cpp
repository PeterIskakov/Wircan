#include <iostream>
#include <span>
#include <filesystem>
#include <optional>

import buildsys;

int main(int argc, char* argv[]) {
	if (argc != 2) {
		std::cout << "Invalid number of arguments! You may only have 1!" << std::endl;
		return 0;
	}
	BuildSystem app{};
	std::span<const char*> args(argv, argc);
	app.run(args);
}
