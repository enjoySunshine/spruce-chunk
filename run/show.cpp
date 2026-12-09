#include "rapidjson/document.h"
#include "rapidjson/writer.h"
#include "rapidjson/stringbuffer.h"
#include "rapidjson/stream.h"
#include <cstdio>
#include <cstring>
#include <string>
std::string dump(rapidjson::Document& d) {
  if (d.HasParseError()) return "ERR";
  rapidjson::StringBuffer buf;
  rapidjson::Writer<rapidjson::StringBuffer> w(buf);
  d.Accept(w);
  return buf.GetString();
}
void one(const char* name, const char* in) {
  rapidjson::Document a; a.Parse(in);
  rapidjson::StringStream ss(in);
  rapidjson::Document b; b.ParseStream(ss);
  auto A=dump(a); auto B=dump(b);
  std::printf("%s whole=%s byte=%s same=%d\\n", name, A.c_str(), B.c_str(), A==B);
}
int main() {
  one("esc","\"a\\/b\"");
  one("sq","'A'");
  one("dq","\"A\"");
  one("raw","\"a/b\"");
  return 0;
}
