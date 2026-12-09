#pragma once

#include <stdexcept>
#include <string>
#include <vector>
#include "game/loader/csv.hpp"
#include "game/loader/data_error.hpp"

void check_header(const CsvTable& table, const std::vector<std::string>& columns);

class RowReader {
public:
    RowReader(const CsvTable& table, const CsvRow& row);
    int line() const {return row_.line;}
    const std::string& cell(const std::string& column) const;
    const std::string& required(const std::string& column) const;
    [[noreturn]] void fail(const std::string& column, const std::string& message) const;
    template <class Parse>
    auto in_column(const std::string& column, Parse parse) const -> decltype(parse(std::string())) {
        const std::string& text=cell(column);
        try {
            return parse(text);
        }
        catch (const std::invalid_argument& error) {
            fail(column, error.what());
        }
    }
private:
    const CsvTable& table_;
    const CsvRow& row_;
};