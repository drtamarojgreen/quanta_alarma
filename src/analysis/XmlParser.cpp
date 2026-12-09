#include "analysis/XmlParser.h"
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace quanta {

namespace {

constexpr size_t UTF8_BOM_LEN = 3;
constexpr size_t XML_COMMENT_OPEN_LEN = 4;
constexpr size_t XML_COMMENT_CLOSE_LEN = 3;
constexpr size_t XML_CDATA_OPEN_LEN = 9;
constexpr size_t XML_CDATA_CLOSE_LEN = 3;
constexpr int RADIX_DECIMAL = 10;
constexpr int RADIX_HEX = 16;
constexpr int ASCII_MAX_CODEPOINT = 127;

class XmlStreamParser {
public:
    XmlStreamParser(const std::string& content, const std::string& source)
        : input_(content), source_(source), pos_(0), line_(1) {
        // Skip optional UTF-8 BOM
        if (input_.size() >= UTF8_BOM_LEN &&
            static_cast<unsigned char>(input_[0]) == 0xEF &&
            static_cast<unsigned char>(input_[1]) == 0xBB &&
            static_cast<unsigned char>(input_[2]) == 0xBF) {
            pos_ = UTF8_BOM_LEN;
        }
    }

    XmlNode parseDocument() {
        skipMisc();
        if (eof()) {
            throwError("Empty XML document; expected root element");
        }
        if (peek() != '<') {
            throwError("Expected '<' at start of root XML element");
        }

        XmlNode root = parseElement();
        skipMisc();

        if (!eof()) {
            throwError("Unexpected trailing content after root XML element");
        }
        return root;
    }

private:
    const std::string& input_;
    std::string source_;
    size_t pos_;
    size_t line_;

    bool eof() const { return pos_ >= input_.size(); }

    char peek(size_t offset = 0) const {
        if (pos_ + offset >= input_.size()) return '\0';
        return input_[pos_ + offset];
    }

    char advance() {
        if (eof()) {
            throwError("Unexpected end of XML input");
        }
        char c = input_[pos_++];
        if (c == '\n') {
            line_++;
        }
        return c;
    }

    bool startsWith(const std::string& prefix) const {
        return input_.compare(pos_, prefix.size(), prefix) == 0;
    }

    [[noreturn]] void throwError(const std::string& msg) const {
        std::ostringstream oss;
        oss << "XML Parse Error in " << source_ << " at line " << line_ << ": " << msg;
        throw std::runtime_error(oss.str());
    }

    void skipWhitespace() {
        while (!eof() && std::isspace(static_cast<unsigned char>(peek()))) {
            advance();
        }
    }

    void skipComment() {
        // Assumes startsWith("<!--")
        for (size_t i = 0; i < XML_COMMENT_OPEN_LEN; ++i) advance();
        while (!eof()) {
            if (startsWith("-->")) {
                for (size_t i = 0; i < XML_COMMENT_CLOSE_LEN; ++i) advance();
                return;
            }
            advance();
        }
        throwError("Unterminated XML comment");
    }

    void skipProcessingInstruction() {
        // Assumes startsWith("<?")
        advance();
        advance();
        while (!eof()) {
            if (startsWith("?>")) {
                advance();
                advance();
                return;
            }
            advance();
        }
        throwError("Unterminated XML processing instruction");
    }

    void skipMisc() {
        while (!eof()) {
            skipWhitespace();
            if (startsWith("<!--")) {
                skipComment();
            } else if (startsWith("<?")) {
                skipProcessingInstruction();
            } else {
                break;
            }
        }
    }

    static bool isNameStartChar(char c) {
        unsigned char uc = static_cast<unsigned char>(c);
        return std::isalpha(uc) || c == '_' || c == ':';
    }

    static bool isNameChar(char c) {
        unsigned char uc = static_cast<unsigned char>(c);
        return std::isalnum(uc) || c == '_' || c == '-' || c == '.' || c == ':';
    }

    std::string parseName() {
        if (eof() || !isNameStartChar(peek())) {
            throwError("Expected valid XML identifier name");
        }
        std::string name;
        while (!eof() && isNameChar(peek())) {
            name.push_back(advance());
        }
        return name;
    }

    std::string parseAttributeValue() {
        if (eof() || (peek() != '"' && peek() != '\'')) {
            throwError("Expected quoted attribute value");
        }
        char quote = advance();
        size_t attr_line = line_;
        std::string raw;
        while (!eof() && peek() != quote) {
            if (peek() == '<') {
                throwError("Illegal '<' inside XML attribute value");
            }
            raw.push_back(advance());
        }
        if (eof()) {
            throwError("Unterminated XML attribute value");
        }
        advance(); // consume closing quote
        return XmlParser::decodeEntities(raw, source_, attr_line);
    }

    std::string parseCdata() {
        // Assumes startsWith("<![CDATA[")
        for (size_t i = 0; i < XML_CDATA_OPEN_LEN; ++i) advance();
        std::string data;
        while (!eof()) {
            if (startsWith("]]>")) {
                for (size_t i = 0; i < XML_CDATA_CLOSE_LEN; ++i) advance();
                return data;
            }
            data.push_back(advance());
        }
        throwError("Unterminated CDATA section");
    }

    static std::string trimText(const std::string& s) {
        size_t first = 0;
        while (first < s.size() && std::isspace(static_cast<unsigned char>(s[first]))) {
            first++;
        }
        if (first == s.size()) return "";
        size_t last = s.size() - 1;
        while (last > first && std::isspace(static_cast<unsigned char>(s[last]))) {
            last--;
        }
        return s.substr(first, last - first + 1);
    }

    XmlNode parseElement() {
        if (advance() != '<') {
            throwError("Expected '<' at start of element");
        }

        XmlNode node;
        node.line_number = line_;
        node.tag = parseName();

        // Parse attributes
        while (!eof()) {
            skipWhitespace();
            if (startsWith("/>")) {
                advance();
                advance();
                return node;
            }
            if (peek() == '>') {
                advance();
                break;
            }
            std::string attr_name = parseName();
            skipWhitespace();
            if (eof() || advance() != '=') {
                throwError("Expected '=' after attribute '" + attr_name + "'");
            }
            skipWhitespace();
            if (node.attributes.count(attr_name)) {
                throwError("Duplicate attribute '" + attr_name + "' on element <" + node.tag + ">");
            }
            node.attributes[attr_name] = parseAttributeValue();
        }

        std::string accumulated_text;
        bool has_cdata = false;

        // Parse children and text until closing tag
        while (!eof()) {
            if (startsWith("</")) {
                advance();
                advance();
                std::string close_tag = parseName();
                skipWhitespace();
                if (eof() || advance() != '>') {
                    throwError("Expected '>' in closing tag </" + close_tag + ">");
                }
                if (close_tag != node.tag) {
                    throwError("Mismatched closing tag: expected </" + node.tag + ">, got </" + close_tag + ">");
                }
                node.text = has_cdata ? accumulated_text : trimText(accumulated_text);
                return node;
            } else if (startsWith("<!--")) {
                skipComment();
            } else if (startsWith("<![CDATA[")) {
                accumulated_text += parseCdata();
                has_cdata = true;
            } else if (startsWith("<?")) {
                skipProcessingInstruction();
            } else if (peek() == '<') {
                node.children.push_back(parseElement());
            } else {
                size_t text_line = line_;
                std::string raw_text;
                while (!eof() && peek() != '<') {
                    raw_text.push_back(advance());
                }
                accumulated_text += XmlParser::decodeEntities(raw_text, source_, text_line);
            }
        }

        throwError("Unclosed XML element <" + node.tag + ">");
    }
};

} // namespace

bool XmlNode::hasAttribute(const std::string& key) const {
    return attributes.count(key) > 0;
}

std::string XmlNode::getAttribute(const std::string& key) const {
    auto it = attributes.find(key);
    if (it == attributes.end()) {
        throw std::runtime_error("Missing required XML attribute '" + key + "' on element <" + tag +
                                 "> (line " + std::to_string(line_number) + ")");
    }
    return it->second;
}

const XmlNode* XmlNode::findChild(const std::string& child_tag) const {
    for (const auto& child : children) {
        if (child.tag == child_tag) {
            return &child;
        }
    }
    return nullptr;
}

std::vector<const XmlNode*> XmlNode::findChildren(const std::string& child_tag) const {
    std::vector<const XmlNode*> matches;
    for (const auto& child : children) {
        if (child.tag == child_tag) {
            matches.push_back(&child);
        }
    }
    return matches;
}

bool XmlNode::hasChild(const std::string& child_tag) const {
    return findChild(child_tag) != nullptr;
}

std::string XmlNode::getChildText(const std::string& child_tag) const {
    const XmlNode* child = findChild(child_tag);
    if (child == nullptr) {
        throw std::runtime_error("Missing required XML child element <" + child_tag + "> inside <" +
                                 tag + "> (line " + std::to_string(line_number) + ")");
    }
    return child->text;
}

std::string XmlParser::decodeEntities(const std::string& raw, const std::string& source_name, size_t line_number) {
    std::string decoded;
    decoded.reserve(raw.size());

    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] != '&') {
            decoded.push_back(raw[i]);
            continue;
        }

        size_t semi = raw.find(';', i + 1);
        if (semi == std::string::npos) {
            throw std::runtime_error("XML Entity Error in " + source_name + " at line " +
                                     std::to_string(line_number) + ": Unterminated entity reference");
        }

        std::string entity = raw.substr(i + 1, semi - i - 1);
        if (entity == "amp") {
            decoded.push_back('&');
        } else if (entity == "lt") {
            decoded.push_back('<');
        } else if (entity == "gt") {
            decoded.push_back('>');
        } else if (entity == "quot") {
            decoded.push_back('"');
        } else if (entity == "apos") {
            decoded.push_back('\'');
        } else if (!entity.empty() && entity[0] == '#') {
            int codepoint = 0;
            try {
                if (entity.size() > 2 && (entity[1] == 'x' || entity[1] == 'X')) {
                    codepoint = std::stoi(entity.substr(2), nullptr, RADIX_HEX);
                } else {
                    codepoint = std::stoi(entity.substr(1), nullptr, RADIX_DECIMAL);
                }
            } catch (const std::exception& e) {
                throw std::runtime_error("XML Entity Error in " + source_name + " at line " +
                                         std::to_string(line_number) + ": Invalid numeric entity '&" + entity + ";' (" + e.what() + ")");
            }
            if (codepoint <= 0 || codepoint > ASCII_MAX_CODEPOINT) {
                throw std::runtime_error("XML Entity Error in " + source_name + " at line " +
                                         std::to_string(line_number) + ": Unsupported character codepoint in '&" + entity + ";'");
            }
            decoded.push_back(static_cast<char>(codepoint));
        } else {
            throw std::runtime_error("XML Entity Error in " + source_name + " at line " +
                                     std::to_string(line_number) + ": Unknown XML entity '&" + entity + ";'");
        }
        i = semi;
    }

    return decoded;
}

XmlNode XmlParser::parseString(const std::string& xml_content, const std::string& source_name) {
    XmlStreamParser parser(xml_content, source_name);
    return parser.parseDocument();
}

XmlNode XmlParser::parseFile(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open XML rule file: " + filepath);
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return parseString(buffer.str(), filepath);
}

} // namespace quanta
