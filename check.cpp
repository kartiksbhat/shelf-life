// check.cpp: checks your code the way a reviewer would.
//
// Build it and run it in this folder (on Windows, type .\check instead of ./check):
//
//     g++ -std=c++17 -Wall -o check check.cpp library.cpp menu.cpp
//     ./check
//
// Each line says PASS or FAIL, and a FAIL line says what came back instead. Build check again after every
// change: it holds a copy of your code from the moment it was built. The checks type into your functions
// and read what they print, and checks that save files use temporary files, so your own files stay as they
// are. You do not need to change this file.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
#if defined(_WIN32)
#include <io.h>
#include <atomic>
#include <chrono>
#include <thread>
#else
#include <signal.h>
#include <unistd.h>
#endif

#include "library.hpp"
#include <memory>
#include <tuple>

namespace kitcheck {

constexpr int kSeconds = 10;                      // the most time one check may take
constexpr std::size_t kMaxOutput = 200000;        // the most a check lets your code print

// ---------------------------------------------------------------- what a check can report
struct Failed : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct TooMuchOutput : std::runtime_error {
    TooMuchOutput() : std::runtime_error("") {}
};
struct TypingUsedUp : std::runtime_error {
    TypingUsedUp() : std::runtime_error("") {}
};
struct ReadKeyboard : std::runtime_error {
    ReadKeyboard() : std::runtime_error("") {}
};

void expect(bool ok, const std::string& message) {
    if (!ok) throw Failed(message);
}

// ---------------------------------------------------------------- how values look in a FAIL line
std::string show(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (c == '"') out += "\\\"";
        else out += c;
    }
    return out + "\"";
}
std::string show(const char* text) { return show(std::string(text)); }
std::string show(char c) { return std::string("'") + c + "'"; }
std::string show(bool b) { return b ? "true" : "false"; }
std::string show(double x) {
    if (std::isnan(x)) return "nan";
    if (std::isinf(x)) return x > 0 ? "inf" : "-inf";
    std::ostringstream s;
    s << std::setprecision(12) << x;
    return s.str();
}
template <class T>
std::enable_if_t<std::is_integral_v<T>, std::string> show(T value) { return std::to_string(value); }
template <class T>
std::string show(const std::optional<T>& value) { return value ? show(*value) : "nothing (std::nullopt)"; }
template <class T>
std::string show(const std::vector<T>& values) {
    std::string out = "{";
    for (std::size_t i = 0; i < values.size(); ++i) out += (i ? ", " : "") + show(values[i]);
    return out + "}";
}

// ---------------------------------------------------------------- text helpers
bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

int count(const std::string& text, const std::string& part) {
    int n = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

// The last few lines of a screen, to show in a FAIL line.
std::string tail(const std::string& screen, std::size_t n = 6) {
    std::vector<std::string> lines = lines_of(screen);
    while (!lines.empty() && lines.back().find_first_not_of(' ') == std::string::npos) lines.pop_back();
    if (lines.empty()) return "\n| (nothing was printed)";
    std::string out;
    for (std::size_t i = lines.size() > n ? lines.size() - n : 0; i < lines.size(); ++i) {
        std::string line = lines[i].size() > 88 ? lines[i].substr(0, 85) + "..." : lines[i];
        out += "\n| " + line;
    }
    return out;
}

bool near(double a, double b, double tolerance = 1e-9) {
    return std::fabs(a - b) <= tolerance * std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
}

// ---------------------------------------------------------------- files
std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw Failed("could not open " + path + ": run check in the starter folder (the one with check.cpp)");
    std::ostringstream text;
    text << file.rdbuf();
    std::string s = text.str();
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

void write_file(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

// A file in this folder for one check, deleted when the check ends. .gitignore keeps check-temp-* out of git.
struct TempFile {
    std::string path;
    explicit TempFile(const std::string& name, const std::string& text = "") : path("check-temp-" + name) {
        std::remove(path.c_str());
        if (!text.empty()) write_file(path, text);
    }
    ~TempFile() { std::remove(path.c_str()); }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
};

// ---------------------------------------------------------------- a pretend keyboard and screen
// Screen collects what your code prints. It stops a check that prints far too much (a loop that never ends).
class Screen : public std::streambuf {
public:
    std::string text;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) return traits_type::not_eof(ch);
        if (text.size() >= kMaxOutput) throw TooMuchOutput();
        text.push_back(traits_type::to_char_type(ch));
        return ch;
    }
    std::streamsize xsputn(const char* s, std::streamsize n) override {
        if (text.size() + static_cast<std::size_t>(n) > kMaxOutput) throw TooMuchOutput();
        text.append(s, static_cast<std::size_t>(n));
        return n;
    }
};

// Keys hands your code one typed line at a time, like a person pressing Enter, and shows each line on the
// screen when your code reads it. After the last line it says "end of input", the way Ctrl+Z or Ctrl+D does.
class Keys : public std::streambuf {
public:
    Keys(std::vector<std::string> lines, Screen* echo) : lines_(std::move(lines)), echo_(echo) {}

protected:
    int_type underflow() override {
        if (gptr() < egptr()) return traits_type::to_int_type(*gptr());
        if (next_ >= lines_.size()) {
            if (++reads_after_end_ > 200) throw TypingUsedUp();
            return traits_type::eof();
        }
        line_ = lines_[next_++] + "\n";
        if (echo_) echo_->text += line_;
        setg(&line_[0], &line_[0], &line_[0] + line_.size());
        return traits_type::to_int_type(*gptr());
    }

private:
    std::vector<std::string> lines_;
    Screen* echo_;
    std::size_t next_ = 0;
    int reads_after_end_ = 0;
    std::string line_;
};

// A session: in is the keyboard (the lines you give), out is the screen. screen() is everything shown,
// typed lines included, as a terminal would show it.
struct Session {
    Screen shown;
    Keys keys;
    std::istream in;
    std::ostream out;
    explicit Session(std::vector<std::string> typed = {})
        : keys(std::move(typed), &shown), in(&keys), out(&shown) {
        in.exceptions(std::ios::badbit);
        out.exceptions(std::ios::badbit);
    }
    const std::string& screen() const { return shown.text; }
};

// Stands in for std::cin during a check: the checks type through the in stream your functions receive.
class NoKeyboard : public std::streambuf {
protected:
    int_type underflow() override { throw ReadKeyboard(); }
};

// ---------------------------------------------------------------- the list of checks
struct Check {
    std::string name;
    void (*fn)();
};

std::vector<Check>& all_checks() {
    static std::vector<Check> list;
    return list;
}

bool add(const char* name, void (*fn)()) {
    all_checks().push_back({name, fn});
    return true;
}

#define KIT_JOIN2(a, b) a##b
#define KIT_JOIN(a, b) KIT_JOIN2(a, b)
#define CHECK(name)                                                                                    \
    static void KIT_JOIN(kit_check_, __LINE__)();                                                     \
    [[maybe_unused]] static const bool KIT_JOIN(kit_added_, __LINE__) =                               \
        add(name, KIT_JOIN(kit_check_, __LINE__));                                                     \
    static void KIT_JOIN(kit_check_, __LINE__)()

// ---------------------------------------------------------------- the checks for this task
const char* const kMembers =
    "id,name,joined\n"
    "M001,Meera Nair,2024-07-01\n"
    "M002,Kabir Mehta,2025-01-15\n"
    "M003,Zoya Khan,2026-02-10\n";
const char* const kCatalog =
    "kind,id,title,detail,year,borrower,due\n"
    "Book,B0001,The Monsoon Station,Uday Pandey,2010,,\n"
    "Book,B0002,\"Salt, Ink and Stone\",Divya Naidu,2008,M001,2026-12-10\n"
    "Journal,J0001,Campus Science Review,41,2025,M001,2026-12-12\n"
    "Journal,J0002,Campus Science Review,42,2026,,\n"
    "Book,B0003,Everyday Statistics,Asha Iyer,2021,M002,2026-12-20\n";
const std::string kToday = "2026-12-14";

// Two small files for one check, check-temp-members.csv and check-temp-catalog.csv: load("check-temp-").
struct SmallLibrary {
    TempFile members, catalog;
    explicit SmallLibrary(const std::string& c = kCatalog, const std::string& m = kMembers)
        : members("members.csv", m), catalog("catalog.csv", c) {}
};

Library loaded() {
    Library library;
    library.load("check-temp-");
    expect(library.size() == 5, "load(\"check-temp-\") read " + show(library.size()) + " items from a catalog of 5");
    return library;
}

std::string outcome_text(const Outcome& o) { return "{" + show(o.ok) + ", " + show(o.text) + "}"; }

std::vector<std::string> ids(const std::vector<const MediaItem*>& items) {
    std::vector<std::string> out;
    for (const MediaItem* item : items) out.push_back(item ? item->id() : "nullptr");
    return out;
}

// Text line by line, each line after "| ", for a FAIL message.
std::string as_shown(const std::string& text) {
    std::string shown;
    for (const std::string& line : lines_of(text)) shown += "\n| " + line;
    return shown;
}

// The message of the std::runtime_error that f throws. A FAIL when it throws nothing.
template <class F>
std::string runtime_error_of(F f, const std::string& what_was_done) {
    try {
        f();
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    throw Failed(what_was_done + " should throw std::runtime_error, but it threw nothing");
}

// An item that counts how many of its kind are alive, to see that the library deletes what it owns.
struct Probe : MediaItem {
    static int alive;
    explicit Probe(const std::string& id) : MediaItem(id, "Probe", 2026) { ++alive; }
    ~Probe() override { --alive; }
    std::string kind() const override { return "Probe"; }
    int loan_days() const override { return 1; }
    int fine_per_day() const override { return 1; }
    std::string detail() const override { return ""; }
    std::string describe() const override { return "Probe"; }
};
int Probe::alive = 0;

CHECK("MediaItem is abstract with a virtual destructor, and Book is done") {
    expect(std::is_abstract_v<MediaItem>, "MediaItem should be abstract: its virtual functions end in = 0");
    expect(std::has_virtual_destructor_v<MediaItem>, "MediaItem's destructor should be virtual");
    expect(std::is_base_of_v<MediaItem, Book> && std::is_base_of_v<MediaItem, Journal>,
           "Book and Journal should both derive from MediaItem");
    Book b("B0001", "The Monsoon Station", "Uday Pandey", 2010);
    expect(b.describe() == "The Monsoon Station, by Uday Pandey (2010)" && b.loan_days() == 14 &&
               b.fine_per_day() == 5,
           "Book changed: it describes itself as " + show(b.describe()));
}

CHECK("a Library deletes every item it owns when it ends") {
    Probe::alive = 0;
    {
        Library library;
        for (const char* id : {"P1", "P2", "P3"}) library.add(std::make_unique<Probe>(id));
        expect(Probe::alive == 3, "3 items were added, but " + show(Probe::alive) + " are alive");
    }
    expect(Probe::alive == 0, show(Probe::alive) + " of 3 items are still alive after their Library ended");
}

CHECK("Journal says what kind it is, how long it is lent, its fine and its detail") {
    Journal j("J0002", "Campus Science Review", 42, 2026);
    expect(j.kind() == "Journal", "kind() gave " + show(j.kind()) + ", expected \"Journal\"");
    expect(j.loan_days() == 7, "loan_days() gave " + show(j.loan_days()) + ", expected 7");
    expect(j.fine_per_day() == 10, "fine_per_day() gave " + show(j.fine_per_day()) + ", expected 10");
    expect(j.detail() == "42", "detail() gave " + show(j.detail()) + ", expected the issue as text, \"42\"");
}

CHECK("Journal describes itself, and works through a MediaItem pointer") {
    std::unique_ptr<MediaItem> item = std::make_unique<Journal>("J0002", "Campus Science Review", 42, 2026);
    std::string want = "Campus Science Review, issue 42 (2026)";
    expect(item->describe() == want, "describe() gave " + show(item->describe()) + ", expected " + show(want));
    expect(item->kind() == "Journal" && item->loan_days() == 7,
           "through a MediaItem pointer, kind() gave " + show(item->kind()) + " and loan_days() " +
               show(item->loan_days()) + ": expected \"Journal\" and 7");
    want = "Journal,J0002,Campus Science Review,42,2026,,";
    expect(item->csv_line() == want, "csv_line() gave " + show(item->csv_line()) + ", expected " + show(want));
}

CHECK("fine: nothing when on time or on the shelf; Rs 5 or Rs 10 for each day late") {
    Book b("B0001", "The Monsoon Station", "Uday Pandey", 2010);
    Journal j("J0002", "Campus Science Review", 42, 2026);
    expect(b.fine("2026-12-20") == 0,
           "a book on the shelf owes nothing, but fine() gave " + show(b.fine("2026-12-20")));
    b.lend_to("M001", "2026-12-10");
    j.lend_to("M001", "2026-12-10");
    const std::pair<const char*, int> book_cases[] = {{"2026-12-09", 0}, {"2026-12-10", 0}, {"2026-12-11", 5},
                                                      {"2026-12-13", 15}, {"2027-01-10", 155}};
    for (const auto& [day, want] : book_cases)
        expect(b.fine(day) == want, "a book due 2026-12-10, back on " + std::string(day) + ": fine() gave " +
                                        show(b.fine(day)) + ", expected " + show(want));
    expect(j.fine("2026-12-13") == 30, "a journal due 2026-12-10, back on 2026-12-13: fine() gave " +
                                           show(j.fine("2026-12-13")) + ", expected 30 (3 days at Rs 10)");
}

CHECK("load reads the members and every item, as a Book or a Journal") {
    SmallLibrary files;
    Library library = loaded();
    expect(library.members() == 3, "load read " + show(library.members()) + " members, expected 3");
    const Journal* j = dynamic_cast<const Journal*>(library.item("J0002"));
    expect(j && j->issue() == 42, "J0002 should be loaded as a Journal with issue 42");
    const Book* b = dynamic_cast<const Book*>(library.item("B0002"));
    expect(b && b->author() == "Divya Naidu" && b->title() == "Salt, Ink and Stone",
           "B0002 should be a Book: \"Salt, Ink and Stone\" by Divya Naidu");
    expect(b->borrower() == "M001" && b->due() == "2026-12-10",
           "B0002 is on loan to M001 until 2026-12-10, but was loaded with " + show(b->borrower()) + " and " +
               show(b->due()));
    expect(library.item("B0001") && library.item("B0001")->on_shelf(), "B0001 should be on the shelf");
}

CHECK("load replaces what was there") {
    SmallLibrary files;
    Library library = loaded();
    library.load("check-temp-");
    expect(library.size() == 5 && library.members() == 3, "after a second load there are " +
                                                               show(library.size()) + " items and " +
                                                               show(library.members()) + " members: expected 5 and 3");
}

CHECK("load throws std::runtime_error with the file and line it cannot use") {
    const std::string head = "kind,id,title,detail,year,borrower,due\n";
    const std::string ok = "Book,B0001,The Monsoon Station,Uday Pandey,2010,,\n";
    const std::pair<std::string, std::string> cases[] = {
        {"kind,id,title\n", "line 1: the first line should be kind,id,title,detail,year,borrower,due"},
        {head + ok + "Book,B0002,Everyday Statistics,Asha Iyer,2021,\n", "line 3: expected 7 fields, found 6"},
        {head + ok + ok, "line 3: B0001 is in the file twice"},
        {head + "Book,B0002,Everyday Statistics,Asha Iyer,20x6,,\n", "line 2: 20x6 is not a year"},
        {head + ok + "\nJournal,J0001,Campus Science Review,x2,2025,,\n", "line 4: x2 is not an issue number"},
        {head + "Magazine,G0001,Hill Views,7,2026,,\n", "line 2: Magazine is not Book or Journal"},
        {head + ok + "Book,B0002,Everyday Statistics,Asha Iyer,2021,M999,2026-12-20\n",
         "line 3: there is no member M999"},
        {head + "Book,B0002,Everyday Statistics,Asha Iyer,2021,M001,2026-13-01\n", "line 2: 2026-13-01 is not a date"}};
    for (const auto& [text, reason] : cases) {
        SmallLibrary files(text);
        std::string want = files.catalog.path + " " + reason;
        Library library;
        std::string what = runtime_error_of([&library] { library.load("check-temp-"); },
                                            "load of the catalog" + as_shown(text) + "\n");
        expect(what == want, "for the catalog" + as_shown(text) + "\nload threw " + show(what) + ", expected " +
                                 show(want));
    }
    TempFile members("members.csv", kMembers), no_catalog("catalog.csv");
    Library library;
    std::string what = runtime_error_of([&library] { library.load("check-temp-"); }, "load with no catalog.csv");
    expect(what == "Cannot open check-temp-catalog.csv", "with no catalog.csv, load threw " + show(what) +
                                                             ", expected \"Cannot open check-temp-catalog.csv\"");
}

CHECK("lend: a book for 14 days, a journal for 7") {
    SmallLibrary files;
    Library library = loaded();
    Outcome o = library.lend("B0001", "M003", kToday);
    std::string want = "B0001 is lent to Zoya Khan until 2026-12-28.";
    expect(o.ok && o.text == want, "lend(\"B0001\", \"M003\", \"2026-12-14\") gave " + outcome_text(o) +
                                       ", expected {true, " + show(want) + "}");
    const MediaItem* b = library.item("B0001");
    expect(b->borrower() == "M003" && b->due() == "2026-12-28", "after lending, B0001 has the borrower " +
                                                                    show(b->borrower()) + " and is due " +
                                                                    show(b->due()));
    o = library.lend("J0002", "M003", "2026-12-30");
    want = "J0002 is lent to Zoya Khan until 2027-01-06.";
    expect(o.ok && o.text == want, "lend(\"J0002\", \"M003\", \"2026-12-30\") gave " + outcome_text(o) +
                                       ", expected {true, " + show(want) + "}");
}

CHECK("lend says why not: no such item or member, an item that is out, a member with 3 items") {
    SmallLibrary files;
    Library library = loaded();
    const std::tuple<const char*, const char*, std::string> cases[] = {
        {"B9999", "M001", "There is no item B9999."},
        {"B0001", "M999", "There is no member M999."},
        {"B0002", "M003", "B0002 is out, due back 2026-12-10."}};
    for (const auto& [item, member, want] : cases) {
        Outcome o = library.lend(item, member, kToday);
        expect(!o.ok && o.text == want, "lend(" + show(item) + ", " + show(member) + ", ...) gave " +
                                            outcome_text(o) + ", expected {false, " + show(want) + "}");
    }
    Outcome o = library.lend("B0001", "M001", kToday);
    expect(o.ok, "Meera Nair has 2 items, so B0001 can be lent to her as a third; lend gave " + outcome_text(o));
    o = library.lend("J0002", "M001", kToday);
    std::string want = "Meera Nair already has 3 items: one must come back first.";
    expect(!o.ok && o.text == want, "a fourth item for Meera Nair gave " + outcome_text(o) + ", expected {false, " +
                                        show(want) + "}");
}

CHECK("take_back: on time, or late with the fine, and the item is on the shelf again") {
    SmallLibrary files;
    Library library = loaded();
    const std::tuple<const char*, const char*, std::string> cases[] = {
        {"B0003", "2026-12-14", "B0003 is back on time."},
        {"B0002", "2026-12-14", "B0002 is back 4 days late: the fine is Rs 20."},
        {"J0001", "2026-12-13", "J0001 is back 1 day late: the fine is Rs 10."}};
    for (const auto& [item, day, want] : cases) {
        Outcome o = library.take_back(item, day);
        expect(o.ok && o.text == want, "take_back(" + show(item) + ", " + show(day) + ") gave " + outcome_text(o) +
                                           ", expected {true, " + show(want) + "}");
        expect(library.item(item)->on_shelf(), std::string(item) + " should be on the shelf after take_back");
    }
}

CHECK("take_back says why not: no such item, or an item that is not on loan") {
    SmallLibrary files;
    Library library = loaded();
    Outcome o = library.take_back("B9999", kToday);
    expect(!o.ok && o.text == "There is no item B9999.", "take_back(\"B9999\", ...) gave " + outcome_text(o));
    o = library.take_back("B0001", kToday);
    expect(!o.ok && o.text == "B0001 is not on loan.", "take_back(\"B0001\", ...) gave " + outcome_text(o) +
                                                           ", expected {false, \"B0001 is not on loan.\"}");
}

CHECK("overdue: items due before today, the longest overdue first") {
    SmallLibrary files;
    Library library = loaded();
    const std::pair<const char*, std::vector<std::string>> cases[] = {
        {"2026-12-14", {"B0002", "J0001"}}, {"2026-12-12", {"B0002"}}, {"2026-12-10", {}},
        {"2026-12-21", {"B0002", "J0001", "B0003"}}};
    for (const auto& [day, want] : cases) {
        std::vector<std::string> got = ids(library.overdue(day));
        expect(got == want, "overdue(" + show(day) + ") gave " + show(got) + ", expected " + show(want));
    }
    library.lend("J0002", "M003", "2026-12-08");          // due 2026-12-15
    library.lend("B0001", "M002", "2026-12-01");          // due 2026-12-15 as well
    std::vector<std::string> want = {"B0002", "J0001", "B0001", "J0002"};
    std::vector<std::string> got = ids(library.overdue("2026-12-16"));
    expect(got == want, "with B0001 and J0002 both due 2026-12-15, overdue(\"2026-12-16\") gave " + show(got) +
                            ", expected " + show(want) + " (the same due date: the smaller id first)");
}

CHECK("save writes the header and one csv_line for each item") {
    SmallLibrary files;
    Library library = loaded();
    library.save("check-temp-");
    std::string got = read_file(files.catalog.path);
    expect(got == kCatalog, "load then save should give back the same catalog. save wrote" + as_shown(got) +
                                "\nexpected" + as_shown(kCatalog));
    library.lend("B0001", "M003", kToday);
    library.save("check-temp-");
    got = read_file(files.catalog.path);
    std::string line = "Book,B0001,The Monsoon Station,Uday Pandey,2010,M003,2026-12-28\n";
    expect(contains(got, line), "after lending B0001, save should write " + show(line) + " It wrote" + as_shown(got));
}

CHECK("save throws std::runtime_error when it cannot write") {
    SmallLibrary files;
    Library library = loaded();
    std::string folder = "check-temp-no-such-folder/";
    std::string what = runtime_error_of([&library, &folder] { library.save(folder); },
                                        "save(" + show(folder) + "), into a folder that is not there,");
    std::string want = "Cannot write " + folder + "catalog.csv";
    expect(what == want, "save threw " + show(what) + ", expected " + show(want));
}

CHECK("the program: lend, take back with a fine, then 0 saves the catalog") {
    SmallLibrary files;
    Session s({"2", "b0001", "m003", "3", "b0002", "0"});
    int code = run(s.in, s.out, "check-temp-", kToday);
    for (const char* text : {"B0001 is lent to Zoya Khan until 2026-12-28.",
                             "B0002 is back 4 days late: the fine is Rs 20.", "Goodbye."})
        expect(contains(s.screen(), text), "the screen should show " + show(text) + " It shows:" + tail(s.screen(), 8));
    std::string saved = read_file(files.catalog.path);
    for (const char* line : {"Book,B0001,The Monsoon Station,Uday Pandey,2010,M003,2026-12-28\n",
                             "Book,B0002,\"Salt, Ink and Stone\",Divya Naidu,2008,,\n"})
        expect(contains(saved, line), "after 0, catalog.csv should hold " + show(line) + " It holds:" +
                                          as_shown(saved));
    expect(code == 0, "run() returned " + show(code) + "; expected 0");
}

CHECK("the program: the overdue list and a member's items") {
    SmallLibrary files;
    Session s({"4", "5", "m001"});
    run(s.in, s.out, "check-temp-", kToday);
    const std::string& screen = s.screen();
    std::size_t b = screen.find("  B0002  "), j = screen.find("  J0001  ");
    expect(contains(screen, "2 items overdue on 2026-12-14:") && b != std::string::npos &&
               j != std::string::npos && b < j,
           "4 should list B0002 and then J0001 as overdue. The screen:" + tail(screen, 12));
    expect(contains(screen, "Meera Nair (M001, a member since 2024-07-01) has 2 items:"),
           "5 and m001 should show Meera Nair's 2 items. The screen:" + tail(screen, 6));
}

CHECK("the program will not start, or save over the files, when a line is bad") {
    std::string text = std::string(kCatalog) + "Book,B0004,Everyday Botany,Ravi Rao,1999,M007,2026-12-01\n";
    SmallLibrary files(text);
    Session s({"0"});
    int code = run(s.in, s.out, "check-temp-", kToday);
    std::string want = "Shelf Life cannot start: check-temp-catalog.csv line 7: there is no member M007";
    expect(contains(s.screen(), want), "the screen should say " + show(want) + " It shows:" + tail(s.screen(), 4));
    expect(code == 1, "run() returned " + show(code) + "; expected 1");
    expect(read_file(files.catalog.path) == text, "catalog.csv was changed: a program that cannot read its "
                                                  "files must not save over them");
}

// ---------------------------------------------------------------- running them
const char* running = nullptr;        // the check that is running now
std::size_t running_no = 0;
bool on_terminal = false;

const char* const kCrashMemory =
    "your code crashed the program: it used memory it does not own. Usual causes: an index past\n"
    "        the end of an array or vector, a pointer to nothing (nullptr), an object already deleted,\n"
    "        or a function that keeps calling itself.";
const char* const kCrashDivide =
    "your code crashed the program: a whole number was divided by zero. Check the number before\n"
    "        you divide with / or %.";
const char* const kCrashStack =
    "your code crashed the program: the stack ran out, which usually means a function keeps calling\n"
    "        itself and never reaches the case that stops it.";
const char* const kCrashAbort =
    "your code stopped the program (abort). Read any message printed just above. Usual causes: * or\n"
    "        .value() on an empty std::optional, an index past the end of a vector, an exception thrown\n"
    "        out of a destructor, or memory deleted twice.";
const char* const kCrashOther = "your code crashed the program.";
const char* const kTooSlow =
    "still running after 10 seconds: look for a loop that never ends. A stream that failed (for\n"
    "        example after letters where a number was expected) and was never cleared is the usual cause.";

void raw_write(const char* text) {    // safe to use while the program is crashing
#if defined(_WIN32)
    int ignored = _write(1, text, static_cast<unsigned>(std::strlen(text)));
#else
    ssize_t ignored = ::write(1, text, std::strlen(text));
#endif
    (void)ignored;
}

[[noreturn]] void stop(const char* why) {
    raw_write(on_terminal ? "\r  FAIL  " : "  FAIL  ");
    raw_write(running ? running : "(between two checks)");
    raw_write("\n        ");
    raw_write(why);
    char line[160];
    std::snprintf(line, sizeof line, "\n\nThe checks stopped at check %u of %u. Fix this one, then build check "
                  "and run it again.\n", static_cast<unsigned>(running_no),
                  static_cast<unsigned>(all_checks().size()));
    raw_write(line);
    std::_Exit(1);
}

extern "C" void kit_on_signal(int sig) {
    if (sig == SIGABRT) stop(kCrashAbort);
    if (sig == SIGFPE) stop(kCrashDivide);
    if (sig == SIGSEGV) stop(kCrashMemory);
#if !defined(_WIN32)
    if (sig == SIGBUS) stop(kCrashMemory);
    if (sig == SIGALRM) stop(kTooSlow);
#endif
    stop(kCrashOther);
}

#if defined(_WIN32)
// Windows reports a crash as an exception code, not a signal. The first field of EXCEPTION_POINTERS
// points to an EXCEPTION_RECORD, whose first field is that code.
}  // namespace kitcheck
struct _EXCEPTION_POINTERS;
typedef long(__stdcall* KitCrashFilter)(struct _EXCEPTION_POINTERS*);
extern "C" __declspec(dllimport) KitCrashFilter __stdcall SetUnhandledExceptionFilter(KitCrashFilter);
namespace kitcheck {

long __stdcall on_crash(struct _EXCEPTION_POINTERS* info) {
    unsigned long code = **reinterpret_cast<unsigned long**>(info);
    if (code == 0xC0000005UL) stop(kCrashMemory);   // access violation
    if (code == 0xC0000094UL) stop(kCrashDivide);   // integer divide by zero
    if (code == 0xC00000FDUL) stop(kCrashStack);    // stack overflow
    stop(kCrashOther);
}

std::atomic<long long> deadline{0};   // milliseconds on the steady clock; 0 while no check runs

long long now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
void watch_for_crashes() {
    SetUnhandledExceptionFilter(on_crash);
    std::signal(SIGABRT, kit_on_signal);
    std::thread([] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            long long at = deadline.load();
            if (at && now_ms() > at) stop(kTooSlow);
        }
    }).detach();
}
void arm() { deadline = now_ms() + kSeconds * 1000LL; }
void disarm() { deadline = 0; }
#else
void watch_for_crashes() {
    static char spare_stack[1 << 16];     // the crash report needs a stack even when the stack ran out
    stack_t spare;
    std::memset(&spare, 0, sizeof spare);
    spare.ss_sp = spare_stack;
    spare.ss_size = sizeof spare_stack;
    sigaltstack(&spare, nullptr);
    struct sigaction action;
    std::memset(&action, 0, sizeof action);
    action.sa_handler = kit_on_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_ONSTACK;
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGABRT, SIGALRM}) sigaction(sig, &action, nullptr);
}
void arm() { alarm(kSeconds); }
void disarm() { alarm(0); }
#endif

std::string kind_of(const std::exception& e) {
    if (dynamic_cast<const std::invalid_argument*>(&e)) return "std::invalid_argument";
    if (dynamic_cast<const std::out_of_range*>(&e)) return "std::out_of_range";
    if (dynamic_cast<const std::length_error*>(&e)) return "std::length_error";
    if (dynamic_cast<const std::domain_error*>(&e)) return "std::domain_error";
    if (dynamic_cast<const std::logic_error*>(&e)) return "std::logic_error";
    if (dynamic_cast<const std::overflow_error*>(&e)) return "std::overflow_error";
    if (dynamic_cast<const std::range_error*>(&e)) return "std::range_error";
    if (dynamic_cast<const std::ios_base::failure*>(&e)) return "std::ios_base::failure";
    if (dynamic_cast<const std::runtime_error*>(&e)) return "std::runtime_error";
    if (dynamic_cast<const std::bad_alloc*>(&e)) return "std::bad_alloc";
    if (dynamic_cast<const std::bad_cast*>(&e)) return "std::bad_cast";
    return "an exception";
}

std::string explain_current() {
    try {
        throw;
    } catch (const Failed& e) {
        return e.what();
    } catch (const TooMuchOutput&) {
        return "your code printed more than 200,000 characters, so a loop probably never ends. A stream that "
               "failed (for example after letters where a number was expected) and was never cleared is the "
               "usual cause.";
    } catch (const TypingUsedUp&) {
        return "your code kept reading after the typing ran out. When reading fails at the end of input, leave "
               "the loop.";
    } catch (const ReadKeyboard&) {
        return "your code read from std::cin. Read from the in stream your function receives, so the checks "
               "(and anything else) can type into it.";
    } catch (const std::logic_error& e) {
        std::string what = e.what();
        if (what.rfind("TODO ", 0) == 0) return "not written yet: " + what;
        return "your code threw " + kind_of(e) + ": " + what;
    } catch (const std::bad_optional_access&) {
        return "your code threw std::bad_optional_access: it used .value() on an empty std::optional.";
    } catch (const std::exception& e) {
        return "your code threw " + kind_of(e) + ": " + e.what();
    } catch (...) {
        return "your code threw something that is not a std::exception.";
    }
}

// Lines of at most 92 characters, so the report fits a terminal 100 characters wide. Lines that start
// with "| " show your program's screen and stay as they are.
std::string wrap(const std::string& text, std::size_t width = 92) {
    std::string out;
    for (const std::string& line : lines_of(text)) {
        if (!out.empty()) out += "\n";
        if (line.rfind("| ", 0) == 0 || line.size() <= width) {
            out += line;
            continue;
        }
        std::string rest = line;
        while (rest.size() > width) {
            std::size_t cut = rest.rfind(' ', width);
            if (cut == std::string::npos || cut == 0) cut = width;
            out += rest.substr(0, cut) + "\n";
            rest = rest.substr(rest[cut] == ' ' ? cut + 1 : cut);
        }
        out += rest;
    }
    return out;
}

void say(const std::string& text) {
    std::fputs(text.c_str(), stdout);
    std::fflush(stdout);
}

int run_all() {
#if defined(_WIN32)
    on_terminal = _isatty(_fileno(stdout)) != 0;
#else
    on_terminal = isatty(fileno(stdout)) != 0;
#endif
    watch_for_crashes();
    std::streambuf* real_cout = std::cout.rdbuf();
    std::streambuf* real_cerr = std::cerr.rdbuf();
    std::streambuf* real_clog = std::clog.rdbuf();
    std::streambuf* real_cin = std::cin.rdbuf();

    say("Checking your code\n\n");
    std::size_t passed = 0;
    for (const Check& c : all_checks()) {
        running = c.name.c_str();
        ++running_no;
        if (on_terminal) say("  ....  " + c.name);
        Screen stray;
        NoKeyboard no_keys;
        std::cout.rdbuf(&stray);
        std::cerr.rdbuf(&stray);
        std::clog.rdbuf(&stray);
        std::cin.rdbuf(&no_keys);
        std::cin.exceptions(std::ios::badbit);
        std::string problem;
        arm();
        try {
            c.fn();
        } catch (...) {
            problem = explain_current();
            if (problem.empty()) problem = "failed";
        }
        disarm();
        std::cout.rdbuf(real_cout);
        std::cerr.rdbuf(real_cerr);
        std::clog.rdbuf(real_clog);
        std::cin.rdbuf(real_cin);
        std::cin.exceptions(std::ios::goodbit);
        std::cin.clear();
        if (!problem.empty() && !stray.text.empty() && problem.rfind("not written yet", 0) != 0)
            problem += "\n(Your code also printed to std::cout. Print to the out stream your function receives.)";
        std::string line = (on_terminal ? "\r" : "") + std::string(problem.empty() ? "  PASS  " : "  FAIL  ") + c.name;
        if (!problem.empty()) {
            for (const std::string& part : lines_of(wrap(problem))) line += "\n        " + part;
        } else {
            ++passed;
        }
        say(line + "\n");
    }
    running = nullptr;
    say("\n" + std::to_string(passed) + " of " + std::to_string(all_checks().size()) + " checks passed.\n");
    if (passed == all_checks().size())
        say("Your code does everything the checker tests. Now work through the test plan in the guide.\n");
    std::fflush(nullptr);
    std::_Exit(passed == all_checks().size() ? 0 : 1);
}

}  // namespace kitcheck

int main() { return kitcheck::run_all(); }
