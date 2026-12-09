#pragma once
#include <istream>
#include <string>
#include <vector>

struct CsvRow {
    int line=0;
    std::vector<std::string> cells;
};

struct CsvTable {
    std::string source;
    int header_line=0;
    std::vector<std::string> header;
    std::vector<CsvRow> rows;
};

CsvTable parse_csv(std::istream& in, const std::string& source);
CsvTable read_csv(const std::string& path);