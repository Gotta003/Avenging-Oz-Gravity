//
// Created by gotta-franco on 12/6/26.
//
#include "game/loader/csv.hpp"
#include <fstream>
#include <set>
#include "game/loader/data_error.hpp"

namespace {
    bool is_space(char c) {
        return c==' ' || c=='\t' || c=='\r' || c=='\n';
    }

    std::string trim(const std::string& text) {
        std::size_t begin=0;
        std::size_t end=text.size();
        while (begin<end && is_space(text[begin])) ++begin;
        while (end>begin && is_space(text[end-1])) --end;
        return text.substr(begin, end-begin);
    }

    std::vector<std::string> split(const std::string& line, char delimiter) {
        std::vector<std::string> cells;
        std::size_t start=0;
        while (true) {
            const std::size_t pos=line.find(delimiter, start);
            if (pos==std::string::npos) {
                cells.push_back(trim(line.substr(start)));
                break;
            }
            cells.push_back(trim(line.substr(start, pos-start)));
            start=pos+1;
        }
        return cells;
    }

    bool is_blank(const std::string& line) {
        return trim(line).empty();
    }

    void check_header(const std::vector<std::string>& header, const std::string& source, int line) {
        std::set<std::string> seen;
        for (std::size_t i=0; i<header.size(); ++i) {
            if (header[i].empty()) {
                throw DataError(source, line, "", "empty column name at position "+std::to_string(i+1));
            }
            if (!seen.insert(header[i]).second) {
                throw DataError(source, line, header[i], "duplicate column");
            }
        }
    }
}

CsvTable parse_csv(std::istream& in, const std::string& source) {
    CsvTable table;
    table.source=source;
    char delimiter=',';
    bool have_header=false;
    int line_number=0;
    std::string line;
    while (std::getline(in, line)) {
        ++line_number;
        if (line_number==1 && line.compare(0, 3, "\xEF\xBB\xBF")==0) {
            line.erase(0, 3);
        }
        if (!line.empty() && line.back()=='\r') {
            line.pop_back();
        }
        if (is_blank(line)) {
            continue;
        }
        if (!have_header) {
            delimiter=(line.find(';')!=std::string::npos) ? ';' : ',';
            table.header=split(line, delimiter);
            check_header(table.header, source, line_number);
            have_header=true;
            continue;
        }
        std::vector<std::string> cells=split(line, delimiter);
        if (cells.size()!=table.header.size()) {
            throw DataError(source, line_number, "", "expected "+std::to_string(table.header.size())+" columns, got "+std::to_string(cells.size()));
        }
        table.rows.push_back(CsvRow{line_number, std::move(cells)});
    }
    if (!have_header) {
        throw DataError(source, 0, "", "file is empty (no header row)");
    }
    return table;
}

CsvTable read_csv(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw DataError(path, 0, "", "cannot open file");
    }
    return parse_csv(file, path);
}