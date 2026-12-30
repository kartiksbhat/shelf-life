# Shelf Life

A library desk for the command line, in C++: books and journals that share one base class, loans with due dates, fines for late returns, an overdue list, and a catalog kept in a CSV file.

**Built for:** Workora C++ Programming, Task 6 (Library Management System)

![The program running in a terminal](screenshot.png)

## What it does

- Books and journals share the base class MediaItem; each says for itself how long it is lent and what a late day costs
- Lends a book for 14 days and a journal for 7, with at most 3 items to one member
- Takes items back and works out the fine: Rs 5 a day for a book, Rs 10 a day for a journal
- Lists the overdue items, the longest overdue first, with the fine so far
- Owns every item through std::unique_ptr, so each one is deleted exactly once
- Reads its CSV files at the start and writes the catalog at the end, and will not start, or save over the file, when a line is broken

## Build and run it

You need a C++17 compiler: g++ 9 or newer, clang 10 or newer, or Visual Studio 2019 or newer.

1. Build it: `g++ -std=c++17 -Wall -o shelf-life main.cpp library.cpp menu.cpp`
2. Run it: `./shelf-life 2026-12-14`. The date tells it which day to treat as today; without one it uses the date on your computer. It reads the data folder, shows the menu and saves data/catalog.csv when you choose 0.
3. To start again with the made-up data, copy the data folder from a fresh unzip of the kit.

## How I checked it

- `g++ -std=c++17 -Wall -o check check.cpp library.cpp menu.cpp`, then `./check`, runs the checks that came with the task.
- All 18 of 18 automated checks pass (`screenshot-checks.png`).
- Tested manually in PowerShell with `.\shelf-life 2026-12-14`: searching items, lending books (14 days) and journals (7 days), enforcing the 3-item loan limit, returning items with late fines (Rs 5/day for books, Rs 10/day for journals), viewing overdue items, checking a member's loans, and saving back to `data/catalog.csv`.

![Automated checker passing 18 of 18 checks](screenshot-checks.png)
## What this project taught me

Designing `MediaItem` as an abstract base class with pure virtual functions and a virtual destructor made it clean to handle both `Book` and `Journal` polymorphically inside one `Library` collection. Using `std::unique_ptr` ensured safe memory ownership without manual `delete` calls. I also practiced strict CSV validation with line-numbered `std::runtime_error` messages so corrupted files are caught before modifying any data.
