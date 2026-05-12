
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace axion {

class Preprocessor {
public:
    explicit Preprocessor(std::string source,
                          std::string basePath = "",
                          std::vector<std::string> includePaths = {});


    std::string process();

private:
    std::string source;
    std::string basePath;
    std::vector<std::string> includePaths;
    std::size_t pos = 0;
    int line = 1;

    std::unordered_map<std::string, std::string> defines;
    std::vector<bool> ifdefStack;

    bool isAtEnd() const;
    char peek() const;
    char advance();
    void skipWhitespace();
    void skipLine();

    std::string readIdentifier();
    std::string readUntilNewline();
    std::string readFilename();

    void processDirective(std::string& output);
    void processHashDirective(std::string& output);
    void processDefine();
    void processInclude(std::string& output);
    void processUseStatement(std::string& output);
    void processIfdef();
    void processIfndef();
    void processEndif();

    std::string expandMacros(const std::string& text);
    std::string readFile(const std::string& filename);

    bool shouldOutput() const;
};

}
