#pragma once

#include <array>
#include <complex>
#include <iomanip>
#include <istream>
#include <ostream>
#include <string>

struct ComplexLess {
    bool operator()(const std::complex<double>& first, const std::complex<double>& second) const {
        if (first.real() != second.real()) {
            return first.real() < second.real();
        }
        return first.imag() < second.imag();
    }
};

enum class Role { Student, Teacher };

template<Role role>
struct Person {
    int id = 0;
    std::string fullName;
    std::string birthDate;

    bool operator<(const Person& other) const {
        return id < other.id;
    }
};

using Student = Person<Role::Student>;
using Teacher = Person<Role::Teacher>;

template<Role role>
std::ostream& operator<<(std::ostream& output, const Person<role>& person) {
    return output << person.id << ' ' << std::quoted(person.fullName) << ' ' << std::quoted(person.birthDate);
}

template<Role role>
std::istream& operator>>(std::istream& input, Person<role>& person) {
    input >> person.id >> std::ws;
    if (input.peek() != '"') {
        input.setstate(std::ios::failbit);
        return input;
    }

    input >> std::quoted(person.fullName) >> std::ws;
    if (input.peek() != '"') {
        input.setstate(std::ios::failbit);
        return input;
    }

    input >> std::quoted(person.birthDate);
    if (person.id <= 0 || person.fullName.empty() || person.birthDate.empty()) {
        input.setstate(std::ios::failbit);
    }
    return input;
}

inline long long increment(int value) {
    return static_cast<long long>(value) + 1;
}

inline long long twice(int value) {
    return 2LL * value;
}

inline long long square(int value) {
    return 1LL * value * value;
}

struct NamedFunction {
    std::string name;
    long long (*call)(int) = nullptr;

    bool operator<(const NamedFunction& other) const {
        return name < other.name;
    }
};

inline const std::array<NamedFunction, 3> namedFunctions{{
    {"increment", increment}, {"twice", twice}, {"square", square}
}};

inline std::ostream& operator<<(std::ostream& output, const NamedFunction& function) {
    for (const auto& known : namedFunctions) {
        if (known.name == function.name && known.call == function.call) {
            return output << std::quoted(function.name);
        }
    }
    output.setstate(std::ios::failbit);
    return output;
}

inline std::istream& operator>>(std::istream& input, NamedFunction& function) {
    std::string name;
    if (!(input >> std::quoted(name))) {
        return input;
    }
    for (const auto& known : namedFunctions) {
        if (known.name == name) {
            function = known;
            return input;
        }
    }
    input.setstate(std::ios::failbit);
    return input;
}
