//
// Created by gotta-franco on 12/8/26.
//
#include "game/loader/row_reader.hpp"
#include <set>

void check_header(const CsvTable& table, const std::vector<std::string>& columns) {
    const std::set<std::string> expected(columns.begin(), columns.end());
    const std::set<std::string> present(table.header.begin(), table.header.end());
    for (const std::string& name : columns) {
        if (present.count(name)==0) {
            throw DataError(table.source, table.header_line, "", "missing column \""+name+"\"");
        }
    }
    for (const std::string& name : table.header) {
        if (expected.count(name)==0) {
            throw DataError(table.source, table.header_line, name, "unknown column");
        }
    }
}

RowReader::RowReader(const CsvTable& table, const CsvRow& row) : table_(table), row_(row) {}

const std::string& RowReader::cell(const std::string& column) const {
    for (std::size_t i=0; i<table_.header.size(); ++i) {
        if (table_.header[i]==column) {
            return row_.cells[i];
        }
    }
    throw std::logic_error("RowReader: no column \""+column+"\" in "+table_.source);
}

const std::string& RowReader::required(const std::string& column) const {
    const std::string& text=cell(column);
    if (text.empty()) {
        fail(column, "must not be empty");
    }
    return text;
}

void RowReader::fail(const std::string& column, const std::string& message) const {
    throw DataError(table_.source, row_.line, column, message);
}