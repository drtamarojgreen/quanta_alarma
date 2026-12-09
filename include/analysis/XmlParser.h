#ifndef XML_PARSER_H
#define XML_PARSER_H

#include <map>
#include <string>
#include <vector>

namespace quanta {

struct XmlNode {
    std::string tag;
    std::map<std::string, std::string> attributes;
    std::string text;
    std::vector<XmlNode> children;
    size_t line_number = 0;

    bool hasAttribute(const std::string& key) const;
    std::string getAttribute(const std::string& key) const;
    const XmlNode* findChild(const std::string& child_tag) const;
    std::vector<const XmlNode*> findChildren(const std::string& child_tag) const;
    std::string getChildText(const std::string& child_tag) const;
    bool hasChild(const std::string& child_tag) const;
};

class XmlParser {
public:
    static XmlNode parseString(const std::string& xml_content, const std::string& source_name = "<memory>");
    static XmlNode parseFile(const std::string& filepath);
    static std::string decodeEntities(const std::string& raw, const std::string& source_name, size_t line_number);
};

} // namespace quanta

#endif // XML_PARSER_H
