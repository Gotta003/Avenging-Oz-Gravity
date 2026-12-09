//
// Created by gotta-franco on 12/6/26.
//
#include "game/loader/csv.hpp"
#include <fstream>
#include <set>
#include <iterator>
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

    char detect_delimiter(const std::string& text) {
        std::size_t pos=0;
        while (pos<text.size()) {
            std::size_t end=text.find('\n', pos);
            if (end==std::string::npos) {
                end=text.size();
            }
            const std::string line=text.substr(pos, end-pos);
            if (!trim(line).empty()) {
                return line.find(';')!=std::string::npos ? ';' : ',';
            }
            pos=end+1;
        }
        return ',';
    }

    struct Record {
        int line=0;
        std::vector<std::string> cells;
    };

    std::vector<Record> split_records(const std::string& text, char delimiter, const std::string& source) {
        std::vector<Record> records;
        Record current;
        current.line=1;
        std::string cell;
        int line=1;

        auto finish_cell=[&]() {
            current.cells.push_back(cell);
            cell.clear();
        };

        auto finish_record=[&]() {
            finish_cell();
            const bool blank=current.cells.size()==1 && trim(current.cells[0]).empty();
            if (!blank) {
                records.push_back(current);
            }
            current=Record();
            current.line=line;
        };

        std::size_t i=0;
        const std::size_t n=text.size();
        while (i<n) {
            const char c=text[i];
            if (c=='\n') {
                ++line;
                ++i;
                finish_record();
                current.line=line;
                continue;
            }
            if (c==delimiter) {
                finish_cell();
                ++i;
                continue;
            }
            if (c=='\r') {
                ++i;
                continue;
            }
            if (c=='"' && trim(cell).empty()) {
                const int start_line=line;
                cell.clear();
                ++i;
                bool closed=false;
                while (i<n) {
                    if (text[i]=='"') {
                        if (i+1<n && text[i+1]=='"') {
                            cell.push_back('"');
                            i+=2;
                            continue;
                        }
                        closed=true;
                        ++i;
                        break;
                    }
                    if (text[i]=='\n') {
                        ++line;
                    }
                    cell.push_back(text[i]);
                    ++i;
                }
                if (!closed) {
                    throw DataError(source, start_line, "", "quoted cell is never closed");
                }
                while (i<n && (text[i]==' '||text[i]=='\t'||text[i]=='\r')) {
                    ++i;
                }
                if (i<n && text[i]!=delimiter && text[i]!='\n') {
                    throw DataError(source, line, "", "unexpected text after a closing quote");
                }
                continue;
            }
            cell.push_back(c);
            ++i;
        }
        if (!cell.empty()||!current.cells.empty()) {
            finish_record();
        }
        return records;
    }
}

CsvTable parse_csv(std::istream& in, const std::string& source) {
    CsvTable table;
    table.source=source;
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (text.compare(0, 3, "\xEF\xBB\xBF")==0) {
        text.erase(0, 3);
    }
    const char delimiter=detect_delimiter(text);
    const std::vector<Record> records=split_records(text, delimiter, source);
    if (records.empty()) {
        throw DataError(source, 0, "", "file is empty (no header row)");
    }

    auto cleaned=[](std::vector<std::string> cells) {
        for (auto& c:cells) {
            c=trim(c);
        }
        return cells;
    };

    table.header=cleaned(records[0].cells);
    table.header_line=records[0].line;
    check_header(table.header, source, records[0].line);
    for (std::size_t r=1; r<records.size(); ++r) {
        std::vector<std::string> cells=cleaned(records[r].cells);
        if (cells.size()!=table.header.size()) {
            throw DataError(source, records[r].line, "", "expected "+std::to_string(table.header.size())+" columns, got "+std::to_string(cells.size()));
        }
        table.rows.push_back(CsvRow{records[r].line, std::move(cells)});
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