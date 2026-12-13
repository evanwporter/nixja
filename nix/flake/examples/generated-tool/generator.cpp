#include <fstream>

int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    std::ofstream output(argv[1]);
    output << "#include <iostream>\nint main() { std::cout << \"Hello generated tool!\\n\"; }\n";
    return !output;
}
