#include "benchmark.hpp"

int main(int argc, char** argv) {
    try {
        int size = 3000000;
        if (argc == 2) {
            std::string argument = argv[1];
            std::size_t end;
            size = std::stoi(argument, &end);
            if (end != argument.size()) {
                throw std::invalid_argument("Размер должен быть целым числом");
            }
        } else if (argc > 2) {
            throw std::invalid_argument("Запуск: benchmark [максимум элементов]");
        }
        runBenchmark(size);
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }
}
