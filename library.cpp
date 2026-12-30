#include "library.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <utility>

std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::vector<std::string> split_csv(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (quoted) {
            if (c != '"') {
                field += c;
            } else if (i + 1 < line.size() && line[i + 1] == '"') {
                field += '"';
                ++i;
            } else {
                quoted = false;
            }
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',') {
            fields.push_back(field);
            field.clear();
        } else {
            field += c;
        }
    }
    if (quoted) throw std::runtime_error("a quote is not closed");
    fields.push_back(field);
    return fields;
}

std::string csv_field(const std::string& text) {
    bool needs_quotes = text.find_first_of(",\"") != std::string::npos ||
                        (!text.empty() && (text.front() == ' ' || text.back() == ' '));
    if (!needs_quotes) return text;
    std::string quoted = "\"";
    for (char c : text) {
        if (c == '"') quoted += '"';
        quoted += c;
    }
    return quoted + '"';
}

static int days_in_month(int year, int month) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return month == 2 && leap ? 29 : days[month - 1];
}

bool is_date(const std::string& text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
    for (int i : {0, 1, 2, 3, 5, 6, 8, 9})
        if (!std::isdigit(static_cast<unsigned char>(text[i]))) return false;
    int year = std::stoi(text.substr(0, 4)), month = std::stoi(text.substr(5, 2));
    int day = std::stoi(text.substr(8));
    return year >= 1900 && month >= 1 && month <= 12 && day >= 1 && day <= days_in_month(year, month);
}

static std::string two_digits(int n) { return (n < 10 ? "0" : "") + std::to_string(n); }

std::string add_days(const std::string& date, int days) {
    int year = std::stoi(date.substr(0, 4)), month = std::stoi(date.substr(5, 2));
    int day = std::stoi(date.substr(8));
    for (; days > 0; --days) {
        if (++day > days_in_month(year, month)) {
            day = 1;
            if (++month > 12) {
                month = 1;
                ++year;
            }
        }
    }
    for (; days < 0; ++days) {
        if (--day < 1) {
            if (--month < 1) {
                month = 12;
                --year;
            }
            day = days_in_month(year, month);
        }
    }
    return std::to_string(year) + "-" + two_digits(month) + "-" + two_digits(day);
}

static long day_number(const std::string& date) {
    long year = std::stoi(date.substr(0, 4)), month = std::stoi(date.substr(5, 2));
    long day = std::stoi(date.substr(8));
    if (month <= 2) year -= 1;
    long era = year / 400, year_of_era = year - era * 400;
    long day_of_year = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    return era * 146097 + year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
}

int days_between(const std::string& from, const std::string& to) {
    return static_cast<int>(day_number(to) - day_number(from));
}

MediaItem::MediaItem(std::string id, std::string title, int year)
    : id_(std::move(id)), title_(std::move(title)), year_(year) {}

void MediaItem::lend_to(const std::string& member_id, const std::string& due_date) {
    borrower_ = member_id;
    due_ = due_date;
}

void MediaItem::put_back() {
    borrower_.clear();
    due_.clear();
}

std::string MediaItem::csv_line() const {
    return csv_field(kind()) + ',' + csv_field(id()) + ',' + csv_field(title()) + ',' + csv_field(detail()) +
           ',' + std::to_string(year()) + ',' + borrower() + ',' + due();
}

Book::Book(std::string id, std::string title, std::string author, int year)
    : MediaItem(std::move(id), std::move(title), year), author_(std::move(author)) {}

std::string Book::describe() const {
    return title() + ", by " + author_ + " (" + std::to_string(year()) + ")";
}

void Library::add(std::unique_ptr<MediaItem> item) { items_.push_back(std::move(item)); }

const MediaItem* Library::item(const std::string& id) const {
    for (const auto& it : items_)
        if (it->id() == id) return it.get();
    return nullptr;
}

MediaItem* Library::item_to_change(const std::string& id) {
    for (auto& it : items_)
        if (it->id() == id) return it.get();
    return nullptr;
}

const Member* Library::member(const std::string& id) const {
    for (const Member& m : members_)
        if (m.id == id) return &m;
    return nullptr;
}

std::vector<const MediaItem*> Library::find(const std::string& text) const {
    std::vector<const MediaItem*> found;
    std::string part = lower(trim(text));
    if (part.empty()) return found;
    for (const auto& it : items_)
        if (lower(it->id()) == part || lower(it->title()).find(part) != std::string::npos ||
            lower(it->detail()).find(part) != std::string::npos)
            found.push_back(it.get());
    return found;
}

std::vector<const MediaItem*> Library::on_loan_to(const std::string& member_id) const {
    std::vector<const MediaItem*> found;
    for (const auto& it : items_)
        if (it->borrower() == member_id) found.push_back(it.get());
    return found;
}

int whole_number(const std::string& text) {
    if (text.empty() || text.size() > 6) return -1;
    if (text.find_first_not_of("0123456789") != std::string::npos) return -1;
    return std::stoi(text);
}

void Library::load_members(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open " + path);
    std::string line;
    if (!std::getline(file, line) || trim(line) != "id,name,joined")
        throw std::runtime_error(path + " line 1: the first line should be id,name,joined");
    for (int number = 2; std::getline(file, line); ++number) {
        if (trim(line).empty()) continue;
        std::string at = path + " line " + std::to_string(number) + ": ";
        std::vector<std::string> f = split_csv(line);
        if (f.size() != 3)
            throw std::runtime_error(at + "expected 3 fields, found " + std::to_string(f.size()));
        for (std::string& field : f) field = trim(field);
        if (member(f[0])) throw std::runtime_error(at + f[0] + " is in the file twice");
        if (!is_date(f[2])) throw std::runtime_error(at + f[2] + " is not a date");
        members_.push_back({f[0], f[1], f[2]});
    }
}

Journal::Journal(std::string id, std::string title, int issue, int year)
    : MediaItem(std::move(id), std::move(title), year), issue_(issue) {}

std::string Journal::kind() const {
    return "Journal";
}

int Journal::loan_days() const {
    return 7;
}

int Journal::fine_per_day() const {
    return 10;
}

std::string Journal::detail() const {
    return std::to_string(issue_);
}

std::string Journal::describe() const {
    return title() + ", issue " + std::to_string(issue_) + " (" + std::to_string(year()) + ")";
}

int MediaItem::fine(const std::string& returned_on) const {
    if (on_shelf()) return 0;
    int late = days_between(due_, returned_on);
    return late > 0 ? late * fine_per_day() : 0;
}

void Library::load(const std::string& folder) {
    items_.clear();
    members_.clear();
    load_members(folder + "members.csv");
    std::string path = folder + "catalog.csv";
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open " + path);
    std::string line;
    if (!std::getline(file, line) || trim(line) != "kind,id,title,detail,year,borrower,due")
        throw std::runtime_error(path + " line 1: the first line should be kind,id,title,detail,year,borrower,due");
    for (int number = 2; std::getline(file, line); ++number) {
        if (trim(line).empty()) continue;
        std::string at = path + " line " + std::to_string(number) + ": ";
        std::vector<std::string> f;
        try {
            f = split_csv(line);
        } catch (const std::runtime_error& e) {
            throw std::runtime_error(at + e.what());
        }
        if (f.size() != 7)
            throw std::runtime_error(at + "expected 7 fields, found " + std::to_string(f.size()));
        for (std::string& field : f) field = trim(field);
        if (item(f[1])) throw std::runtime_error(at + f[1] + " is in the file twice");
        int year = whole_number(f[4]);
        if (year < 0) throw std::runtime_error(at + f[4] + " is not a year");
        std::unique_ptr<MediaItem> made;
        if (f[0] == "Book") {
            made = std::make_unique<Book>(f[1], f[2], f[3], year);
        } else if (f[0] == "Journal") {
            int issue = whole_number(f[3]);
            if (issue < 0) throw std::runtime_error(at + f[3] + " is not an issue number");
            made = std::make_unique<Journal>(f[1], f[2], issue, year);
        } else {
            throw std::runtime_error(at + f[0] + " is not Book or Journal");
        }
        if (!f[5].empty()) {
            if (!member(f[5])) throw std::runtime_error(at + "there is no member " + f[5]);
            if (!is_date(f[6])) throw std::runtime_error(at + f[6] + " is not a date");
            made->lend_to(f[5], f[6]);
        }
        add(std::move(made));
    }
}

Outcome Library::lend(const std::string& item_id, const std::string& member_id, const std::string& today) {
    MediaItem* target = item_to_change(item_id);
    if (!target) return {false, "There is no item " + item_id + "."};
    const Member* m = member(member_id);
    if (!m) return {false, "There is no member " + member_id + "."};
    if (!target->on_shelf()) return {false, item_id + " is out, due back " + target->due() + "."};
    if (static_cast<int>(on_loan_to(member_id).size()) >= kMaxLoans) {
        return {false, m->name + " already has " + std::to_string(kMaxLoans) + " items: one must come back first."};
    }
    std::string due_date = add_days(today, target->loan_days());
    target->lend_to(member_id, due_date);
    return {true, item_id + " is lent to " + m->name + " until " + due_date + "."};
}

Outcome Library::take_back(const std::string& item_id, const std::string& today) {
    MediaItem* target = item_to_change(item_id);
    if (!target) return {false, "There is no item " + item_id + "."};
    if (target->on_shelf()) return {false, item_id + " is not on loan."};
    int late = days_between(target->due(), today);
    int amount = target->fine(today);
    target->put_back();
    if (late <= 0) return {true, item_id + " is back on time."};
    return {true, item_id + " is back " + std::to_string(late) + (late == 1 ? " day" : " days") +
                      " late: the fine is Rs " + std::to_string(amount) + "."};
}

std::vector<const MediaItem*> Library::overdue(const std::string& today) const {
    std::vector<const MediaItem*> late;
    for (const auto& it : items_) {
        if (!it->on_shelf() && it->due() < today) late.push_back(it.get());
    }
    std::sort(late.begin(), late.end(),
              [](const MediaItem* a, const MediaItem* b) {
                  if (a->due() != b->due()) return a->due() < b->due();
                  return a->id() < b->id();
              });
    return late;
}

void Library::save(const std::string& folder) const {
    std::string path = folder + "catalog.csv";
    std::ofstream file(path);
    if (!file) throw std::runtime_error("Cannot write " + path);
    file << "kind,id,title,detail,year,borrower,due\n";
    for (const auto& it : items_) {
        file << it->csv_line() << '\n';
    }
    file.close();
    if (!file) throw std::runtime_error("Cannot write " + path);
}