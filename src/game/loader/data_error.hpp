#pragma once
#include <stdexcept>
#include <string>

class DataError : public std::runtime_error {
public:
    DataError(const std::string& file, int line, const std::string& column, const std::string& message) : std::runtime_error(format(file, line, column, message)), file_(file), line_(line) {}
    const std::string& file() const {return file_;}
    int line() const {return line_;}
private:
    static std::string format(const std::string& file, int line, const std::string& column, const std::string& message) {
        std::string text=file;
        if (line>0) {
            text+=":"+std::to_string(line);
        }
        text+=": ";
        if (!column.empty()) {
            text+="column \""+column+"\": ";
        }
        text+=message;
        return text;
    }
    std::string file_;
    int line_;
};