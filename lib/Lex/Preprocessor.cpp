#include "axion/Lex/Preprocessor.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace axion {

Preprocessor::Preprocessor(std::string src, std::string base, std::vector<std::string> includes)
    : source(std::move(src)), basePath(std::move(base)), includePaths(std::move(includes)) {}

bool Preprocessor::isAtEnd() const {
    return pos >= source.length();
}

char Preprocessor::peek() const {
    if (isAtEnd()) return '\0';
    return source[pos];
}

char Preprocessor::advance() {
    if (peek() == '\n') line++;
    return source[pos++];
}

void Preprocessor::skipWhitespace() {
    while (!isAtEnd() && (peek() == ' ' || peek() == '\t' || peek() == '\r')) {
        advance();
    }
}

void Preprocessor::skipLine() {
    while (!isAtEnd() && peek() != '\n') {
        advance();
    }
    if (!isAtEnd()) advance();
}

std::string Preprocessor::readIdentifier() {
    std::string id;
    while (!isAtEnd() && (std::isalnum(peek()) || peek() == '_')) {
        id += advance();
    }
    return id;
}

std::string Preprocessor::readUntilNewline() {
    std::string text;
    skipWhitespace();
    while (!isAtEnd() && peek() != '\n') {
        text += advance();
    }
    return text;
}

std::string Preprocessor::readFilename() {
    skipWhitespace();
    if (peek() == '"') {
        advance();
        std::string filename;
        while (!isAtEnd() && peek() != '"') {
            filename += advance();
        }
        if (!isAtEnd()) advance();
        return filename;
    }
    throw std::runtime_error("Expected filename in quotes");
}

bool Preprocessor::shouldOutput() const {
    for (bool cond : ifdefStack) {
        if (!cond) return false;
    }
    return true;
}

void Preprocessor::processDefine() {
    skipWhitespace();
    std::string name = readIdentifier();
    std::string value = readUntilNewline();


    size_t start = value.find_first_not_of(" \t");
    size_t end = value.find_last_not_of(" \t");
    if (start != std::string::npos) {
        value = value.substr(start, end - start + 1);
    } else {
        value = "";
    }

    defines[name] = value;
}

void Preprocessor::processInclude(std::string& output) {
    std::string filename = readFilename();

    std::string fullPath;


    if (!basePath.empty()) {
        fullPath = basePath + "/" + filename;
        std::ifstream testFile(fullPath);
        if (testFile.good()) {
            goto found;
        }
    }


    for (const auto& includePath : includePaths) {
        fullPath = includePath + "/" + filename;
        std::ifstream testFile(fullPath);
        if (testFile.good()) {
            goto found;
        }
    }


    fullPath = filename;

found:
    std::string content = readFile(fullPath);


    Preprocessor includePreproc(content, basePath, includePaths);
    includePreproc.defines = this->defines;
    output += includePreproc.process();


    this->defines = std::move(includePreproc.defines);
}

void Preprocessor::processIfdef() {
    skipWhitespace();
    std::string name = readIdentifier();
    bool defined = defines.find(name) != defines.end();
    ifdefStack.push_back(defined);
}

void Preprocessor::processIfndef() {
    skipWhitespace();
    std::string name = readIdentifier();
    bool defined = defines.find(name) != defines.end();
    ifdefStack.push_back(!defined);
}

void Preprocessor::processEndif() {
    if (!ifdefStack.empty()) {
        ifdefStack.pop_back();
    }
}

void Preprocessor::processDirective(std::string& output) {
    advance();
    skipWhitespace();

    std::string directive = readIdentifier();

    if (directive == "define") {
        processDefine();
    } else if (directive == "ifdef") {
        processIfdef();
    } else if (directive == "ifndef") {
        processIfndef();
    } else if (directive == "endif") {
        processEndif();
    } else {
        throw std::runtime_error("Unknown preprocessor directive: @" + directive);
    }

    skipLine();
}

void Preprocessor::processHashDirective(std::string& output) {
    advance();
    skipWhitespace();

    std::string directive = readIdentifier();

    if (directive == "define") {
        processDefine();
    } else if (directive == "include") {
        if (shouldOutput()) {
            processInclude(output);
        } else {
            readUntilNewline();
        }
    } else if (directive == "ifdef") {
        processIfdef();
    } else if (directive == "ifndef") {
        processIfndef();
    } else if (directive == "endif") {
        processEndif();
    } else {
        throw std::runtime_error("Unknown preprocessor directive: #" + directive);
    }

    skipLine();
}

std::string Preprocessor::expandMacros(const std::string& text) {
    std::string result;
    size_t i = 0;

    while (i < text.length()) {
        if (std::isalpha(text[i]) || text[i] == '_') {
            std::string id;
            while (i < text.length() && (std::isalnum(text[i]) || text[i] == '_')) {
                id += text[i++];
            }

            auto it = defines.find(id);
            if (it != defines.end()) {
                result += it->second;
            } else {
                result += id;
            }
        } else {
            result += text[i++];
        }
    }

    return result;
}

std::string Preprocessor::readFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        throw std::runtime_error("Could not open file: " + filename);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

std::string Preprocessor::process() {
    std::string output;

    while (!isAtEnd()) {
        char c = peek();


        if (c == '@') {
            processDirective(output);
        }

        else if (c == '#') {
            processHashDirective(output);
        }

        else if (c == 'u' && pos + 3 <= source.length() &&
                 source.substr(pos, 3) == "use") {
            processUseStatement(output);
        }
        else if (c == '\n') {
            if (shouldOutput()) {
                output += advance();
            } else {
                advance();
            }
        } else {
            std::string line;
            while (!isAtEnd() && peek() != '\n') {
                line += advance();
            }

            if (shouldOutput()) {
                output += expandMacros(line);
            }
        }
    }

    return output;
}

void Preprocessor::processUseStatement(std::string& output) {
    if (!shouldOutput()) {
        skipLine();
        return;
    }


    pos += 3;
    skipWhitespace();


    std::string imports;
    while (!isAtEnd() && peek() != '|') {
        imports += advance();
    }

    if (isAtEnd() || peek() != '|') {
        throw std::runtime_error("Expected | in use statement");
    }

    advance();
    skipWhitespace();


    std::string filename = readFilename();


    std::string fullPath;
    if (!basePath.empty()) {
        fullPath = basePath + "/" + filename;
    } else {
        fullPath = filename;
    }

    std::string content = readFile(fullPath);


    Preprocessor includePreproc(content, basePath);
    includePreproc.defines = this->defines;
    output += includePreproc.process();

    skipLine();
}

}
