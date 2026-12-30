// main.cpp: starts Shelf Life with the files in data/. The program itself is run() in menu.cpp, which reads
// from the stream in and writes to the stream out: here the keyboard and the screen. Give a date to pretend
// today is that day, which helps when testing fines: ./shelf-life 2026-12-14
// You do not need to change this file.
#define _CRT_SECURE_NO_WARNINGS     // Visual Studio warns about std::localtime; it is safe in this program

#include <ctime>
#include <exception>
#include <iostream>
#include <string>

#include "library.hpp"

// Today's date on this computer, written YYYY-MM-DD.
std::string today_here() {
    std::time_t now = std::time(nullptr);
    char text[11];
    std::strftime(text, sizeof text, "%Y-%m-%d", std::localtime(&now));
    return text;
}

int main(int argc, char* argv[]) {
    std::string today = argc > 1 ? argv[1] : today_here();
    if (!is_date(today)) {
        std::cerr << today << " is not a date: write it as YYYY-MM-DD, such as 2026-12-14\n";
        return 2;
    }
    try {
        return run(std::cin, std::cout, "data/", today);
    } catch (const std::exception& e) {
        std::cerr << "Shelf Life stopped: " << e.what() << '\n';
        return 1;
    }
}
