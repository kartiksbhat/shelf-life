// library.hpp: what Shelf Life can do. library.cpp holds the code, menu.cpp the menu (done), main.cpp
// starts the program and check.cpp tests it. The guide explains every TODO step by step.
#pragma once

#include <cstddef>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

// Done: text without the spaces, tabs and \r at either end, and text in small letters.
std::string trim(const std::string& text);
std::string lower(std::string text);

// Done: CSV with quotes, as in Keep in Touch: the fields of one line, and one field ready to write.
std::vector<std::string> split_csv(const std::string& line);
std::string csv_field(const std::string& text);

// Done: dates written YYYY-MM-DD. is_date checks one; add_days(2026-12-30, 5) is 2027-01-04;
// days_between(from, to) is how many days to is after from (less than 0 when it is before).
bool is_date(const std::string& text);
std::string add_days(const std::string& date, int days);
int days_between(const std::string& from, const std::string& to);

// Done: a whole number written with digits only, such as a year or an issue number; -1 for anything else.
int whole_number(const std::string& text);

// Anything the library lends. It cannot be made on its own (it is abstract): only a Book or a Journal can.
class MediaItem {
public:
    MediaItem(std::string id, std::string title, int year);
    virtual ~MediaItem() = default;           // so deleting a Book through a MediaItem pointer deletes a Book

    const std::string& id() const { return id_; }
    const std::string& title() const { return title_; }
    int year() const { return year_; }

    // On loan: the member who has it and the day it is due back. On the shelf: both "".
    const std::string& borrower() const { return borrower_; }
    const std::string& due() const { return due_; }
    bool on_shelf() const { return borrower_.empty(); }
    void lend_to(const std::string& member_id, const std::string& due_date);
    void put_back();

    // What each kind of item says for itself: every class derived from MediaItem must write these.
    virtual std::string kind() const = 0;              // "Book" or "Journal"
    virtual int loan_days() const = 0;                 // how many days it may be kept
    virtual int fine_per_day() const = 0;              // rupees for each day late
    virtual std::string detail() const = 0;            // its own field in catalog.csv: author, or issue
    virtual std::string describe() const = 0;          // one line for lists

    // TODO 2: the fine if it comes back on returned_on: fine_per_day() for every day after due(). 0 when
    // it is on time, early, or not on loan.
    int fine(const std::string& returned_on) const;

    // Done: the item as one line of catalog.csv: kind,id,title,detail,year,borrower,due
    std::string csv_line() const;

private:
    std::string id_;
    std::string title_;
    int year_;
    std::string borrower_;
    std::string due_;
};

// Done, as an example: a book is lent for 14 days, at Rs 5 for each day late.
class Book : public MediaItem {
public:
    Book(std::string id, std::string title, std::string author, int year);
    const std::string& author() const { return author_; }
    std::string kind() const override { return "Book"; }
    int loan_days() const override { return 14; }
    int fine_per_day() const override { return 5; }
    std::string detail() const override { return author_; }
    std::string describe() const override;            // The Monsoon Station, by Uday Pandey (2010)

private:
    std::string author_;
};

// TODO 1: a journal is lent for 7 days, at Rs 10 for each day late. Its detail is the issue number as
// text ("42"), and it describes itself as: Campus Science Review, issue 42 (2026)
class Journal : public MediaItem {
public:
    Journal(std::string id, std::string title, int issue, int year);
    int issue() const { return issue_; }
    std::string kind() const override;
    int loan_days() const override;
    int fine_per_day() const override;
    std::string detail() const override;
    std::string describe() const override;

private:
    int issue_;
};

// A member of the library. Plain data: Library looks after the list.
struct Member {
    std::string id;          // M007
    std::string name;
    std::string joined;      // YYYY-MM-DD
};

// What lend() and take_back() report: ok, and a sentence to show the person either way.
struct Outcome {
    bool ok = false;
    std::string text;
};

class Library {
public:
    static constexpr int kMaxLoans = 3;       // the most items one member may have at a time

    // TODO 3: read members.csv (done) and catalog.csv from folder, such as "data/", making a Book or a
    // Journal for each line. Throws std::runtime_error naming the file and line of a line it cannot use.
    void load(const std::string& folder);

    // TODO 4: lend an item to a member on the day today.
    Outcome lend(const std::string& item_id, const std::string& member_id, const std::string& today);

    // TODO 5: take an item back on the day today, with the fine if it is late.
    Outcome take_back(const std::string& item_id, const std::string& today);

    // TODO 6: the items on loan and due before today, the longest overdue first.
    std::vector<const MediaItem*> overdue(const std::string& today) const;

    // TODO 7: write catalog.csv back to folder: the header, then one csv_line() for each item.
    void save(const std::string& folder) const;

    // Done: add an item (the library owns it from now on), and look things up; nullptr when there is none.
    void add(std::unique_ptr<MediaItem> item);
    const MediaItem* item(const std::string& id) const;
    const Member* member(const std::string& id) const;
    std::size_t size() const { return items_.size(); }
    std::size_t members() const { return members_.size(); }
    std::vector<const MediaItem*> find(const std::string& text) const;          // id, title or author
    std::vector<const MediaItem*> on_loan_to(const std::string& member_id) const;

private:
    std::vector<std::unique_ptr<MediaItem>> items_;    // the library owns its items
    std::vector<Member> members_;

    MediaItem* item_to_change(const std::string& id);   // Done: like item(), but the item can be changed
    void load_members(const std::string& path);         // Done: the first half of load
};

// The menu, in menu.cpp (done): reads from in, writes to out, keeps the files in folder; today is the date.
int run(std::istream& in, std::ostream& out, const std::string& folder, const std::string& today);
