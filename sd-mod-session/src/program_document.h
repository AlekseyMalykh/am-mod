#ifndef AM_PROGRAM_DOCUMENT_H
#define AM_PROGRAM_DOCUMENT_H
#include "third_party/nlohmann/json.hpp"
#include <string>
#include <vector>
namespace am_program {
using Json=nlohmann::json;
struct Entry {std::string name;Json data;};
struct Sample {unsigned pad,layer;std::string name,file;};
struct Document {
 std::string path,assets;
 std::vector<Entry> programs;
 /* Reads metadata only; owns no native model or live-project state. */
 static Document read(const std::string&);
 std::vector<Sample> samples(unsigned)const;
};
std::string xml_escape(const std::string&);
std::string resolve_sample(const std::string&root,const std::string&relative);
}
#endif
