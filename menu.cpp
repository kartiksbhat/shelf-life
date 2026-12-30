// menu.cpp: Shelf Life's menu, written for you. It only talks to the person at the desk: every decision is
// made by Library and the items, in library.cpp. Read it to see how your functions are used.
#include <cctype>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>

#include "library.hpp"

namespace {

const char* const kMenu =
    "\n"
    "  1  Find items by id, title or author\n"
    "  2  Lend an item\n"
    "  3  Take an item back\n"
    "  4  Overdue items\n"
    "  5  A member's items\n"
    "  0  Save and exit\n";

// One answer from the person at the desk, trimmed, or std::nullopt when the typing has ended.
std::optional<std::string> ask(std::istream& in, std::ostream& out, const std::string& prompt) {
    out << prompt;
    std::string line;
    if (!std::getline(in, line)) return std::nullopt;
    return trim(line);
}

std::string upper(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

// One item on one line: its id, how it describes itself, and where it is.
void show_item(std::ostream& out, const MediaItem& item) {
    out << "  " << item.id() << "  " << item.describe();
    if (!item.on_shelf()) out << "  (out, due " << item.due() << ")";
    out << "\n";
}

// 1: the items that match, one line each. false when the typing ended.
bool find_items(std::istream& in, std::ostream& out, const Library& library) {
    std::optional<std::string> text = ask(in, out, "Id, title or author: ");
    if (!text) return false;
    std::vector<const MediaItem*> found = library.find(*text);
    for (const MediaItem* item : found) show_item(out, *item);
    out << found.size() << (found.size() == 1 ? " item found.\n" : " items found.\n");
    return true;
}

// 2: lend an item. false when the typing ended.
bool lend_item(std::istream& in, std::ostream& out, Library& library, const std::string& today) {
    std::optional<std::string> item = ask(in, out, "Item id: ");
    if (!item) return false;
    std::optional<std::string> member = ask(in, out, "Member id: ");
    if (!member) return false;
    Outcome done = library.lend(upper(*item), upper(*member), today);
    out << (done.ok ? "" : "Not lent: ") << done.text << "\n";
    return true;
}

// 3: take an item back. false when the typing ended.
bool take_item_back(std::istream& in, std::ostream& out, Library& library, const std::string& today) {
    std::optional<std::string> item = ask(in, out, "Item id: ");
    if (!item) return false;
    Outcome done = library.take_back(upper(*item), today);
    out << (done.ok ? "" : "Not taken back: ") << done.text << "\n";
    return true;
}

// 4: the overdue items, the longest overdue first, with the fine so far.
void show_overdue(std::ostream& out, const Library& library, const std::string& today) {
    std::vector<const MediaItem*> late = library.overdue(today);
    out << late.size() << (late.size() == 1 ? " item" : " items") << " overdue on " << today
        << (late.empty() ? ".\n" : ":\n");
    for (const MediaItem* item : late) {
        int days = days_between(item->due(), today);
        out << "  " << item->id() << "  " << std::setw(2) << days << (days == 1 ? " day " : " days")
            << "  Rs " << std::left << std::setw(4) << item->fine(today) << std::right << "  "
            << item->borrower() << "  " << item->title() << "\n";
    }
}

// 5: what one member has. false when the typing ended.
bool member_items(std::istream& in, std::ostream& out, const Library& library) {
    std::optional<std::string> id = ask(in, out, "Member id: ");
    if (!id) return false;
    const Member* m = library.member(upper(*id));
    if (!m) {
        out << "There is no member " << upper(*id) << ".\n";
        return true;
    }
    std::vector<const MediaItem*> items = library.on_loan_to(m->id);
    out << m->name << " (" << m->id << ", a member since " << m->joined << ") has " << items.size()
        << (items.size() == 1 ? " item" : " items") << (items.empty() ? ".\n" : ":\n");
    for (const MediaItem* item : items) show_item(out, *item);
    return true;
}

}  // namespace

int run(std::istream& in, std::ostream& out, const std::string& folder, const std::string& today) {
    Library library;
    try {
        library.load(folder);
    } catch (const std::runtime_error& e) {
        out << "Shelf Life cannot start: " << e.what() << "\n";
        return 1;
    }
    out << "Shelf Life: " << library.size() << " items and " << library.members() << " members, from "
        << folder << ". Today is " << today << ".\n" << kMenu;
    for (bool going = true; going;) {
        std::optional<std::string> choice = ask(in, out, "\nChoose 0-5: ");
        if (!choice || *choice == "0") break;
        if (*choice == "1") {
            going = find_items(in, out, library);
        } else if (*choice == "2") {
            going = lend_item(in, out, library, today);
        } else if (*choice == "3") {
            going = take_item_back(in, out, library, today);
        } else if (*choice == "4") {
            show_overdue(out, library, today);
        } else if (*choice == "5") {
            going = member_items(in, out, library);
        } else {
            out << "Choose a number from 0 to 5." << kMenu;
        }
    }
    try {
        library.save(folder);
    } catch (const std::runtime_error& e) {
        out << "\nNot saved: " << e.what() << "\n";
        return 1;
    }
    out << "\nSaved " << folder << "catalog.csv. Goodbye.\n";
    return 0;
}
