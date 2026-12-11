#include "rapidjson/document.h"
#include "rapidjson/writer.h"
#include "rapidjson/stringbuffer.h"
#include "rapidjson/stream.h"
#include <cstdio>
#include <cstring>
#include <string>

using namespace rapidjson;

// A stream that serves input from several chunks, one byte at a time via
// Peek/Take (no copyOptimization), so the parser cannot see across a chunk
// boundary except byte by byte.
struct ChunkStream {
  typedef char Ch;
  const char* const* chunks;
  size_t nchunks, ci, off, tell;
  ChunkStream(const char* const* c, size_t n) : chunks(c), nchunks(n), ci(0), off(0), tell(0) {}
  Ch Peek() const {
    size_t i = ci, o = off;
    while (i < nchunks && chunks[i][o] == '\0') { ++i; o = 0; }
    return i < nchunks ? chunks[i][o] : '\0';
  }
  Ch Take() {
    while (ci < nchunks && chunks[ci][off] == '\0') { ++ci; off = 0; }
    if (ci >= nchunks) return '\0';
    ++tell;
    return chunks[ci][off++];
  }
  size_t Tell() const { return tell; }
  Ch* PutBegin() { return 0; }
  void Put(Ch) {}
  void Flush() {}
  size_t PutEnd(Ch*) { return 0; }
};

static int fails = 0;

std::string dump(Document& d) {
  if (d.HasParseError()) return "ERR";
  StringBuffer buf;
  Writer<StringBuffer> w(buf);
  d.Accept(w);
  return buf.GetString();
}

void expect(const char* name, const std::string& got, const char* want) {
  bool ok = got == want;
  if (!ok) ++fails;
  std::printf("%-30s got=%-16s want=%-16s %s\n", name, got.c_str(), want, ok ? "PASS" : "FAIL");
}

// whole-string parse vs byte-at-a-time stream parse must agree
void two(const char* name, const char* in, const char* want) {
  Document a; a.Parse(in);
  const char* chunks[1] = { in };
  ChunkStream cs(chunks, 1);
  Document b; b.ParseStream(cs);
  std::string A = dump(a), B = dump(b);
  expect(name, A, want);
  char n2[64]; std::snprintf(n2, sizeof n2, "%s.bytestream", name);
  expect(n2, B, want);
  if (A != B) { ++fails; std::printf("%-30s whole!=stream: %s vs %s FAIL\n", "consistency", A.c_str(), B.c_str()); }
}

// parse with input split into two chunks at the given byte offset
void split(const char* name, const char* in, size_t cut, const char* want) {
  std::string s1(in, cut), s2(in + cut);
  const char* chunks[2] = { s1.c_str(), s2.c_str() };
  ChunkStream cs(chunks, 2);
  Document d; d.ParseStream(cs);
  expect(name, dump(d), want);
}

// decoded in-memory characters must not contain the protecting backslash
void memcheck(const char* name, const char* in, const char* wantChars) {
  Document d; d.Parse(in);
  bool ok = !d.HasParseError() && d.IsString() &&
            std::strlen(d.GetString()) == std::strlen(wantChars) &&
            std::strcmp(d.GetString(), wantChars) == 0;
  if (!ok) ++fails;
  std::printf("%-30s got=%-16s want=%-16s %s\n", name,
              d.HasParseError() ? "ERR" : d.GetString(), wantChars, ok ? "PASS" : "FAIL");
}

int main() {
  // group 1: a/b
  two("esc.a\\/b", "\"a\\/b\"", "\"a\\/b\"");
  memcheck("esc.chars", "\"a\\/b\"", "a/b");
  two("sq.'A'", "'A'", "\"A\"");
  two("dq.\"A\"", "\"A\"", "\"A\"");
  two("sq.'b'", "'b'", "\"b\"");
  two("dq.\"b\"", "\"b\"", "\"b\"");
  two("raw.a/b", "\"a/b\"", "\"a/b\"");

  // group 2: c/d
  two("esc.c\\/d", "\"c\\/d\"", "\"c\\/d\"");
  memcheck("esc2.chars", "\"c\\/d\"", "c/d");
  two("raw.c/d", "\"c/d\"", "\"c/d\"");

  // both protected slashes in one document must both survive
  two("both.[a\\/b,c\\/d]", "[\"a\\/b\",\"c\\/d\"]", "[\"a\\/b\",\"c\\/d\"]");
  two("both.mixed", "[\"a\\/b\",\"c/d\"]", "[\"a\\/b\",\"c/d\"]");
  two("both.raw", "[\"a/b\",\"c/d\"]", "[\"a/b\",\"c/d\"]");

  // chunk boundaries
  split("cut.a\\/b|\\/", "\"a\\/b\"", 3, "\"a\\/b\"");   // between '\' and '/'
  split("cut.a\\/b|esc", "\"a\\/b\"", 2, "\"a\\/b\"");   // before backslash
  split("cut.'|A'", "'A'", 1, "\"A\"");                  // between quote and A
  split("cut.a|/b", "\"a/b\"", 2, "\"a/b\"");            // raw slash unaffected
  split("cut.c\\/d|\\/", "\"c\\/d\"", 3, "\"c\\/d\"");   // second group, between '\' and '/'
  split("cut.'|b'", "'b'", 1, "\"b\"");                  // between quote and b

  std::printf(fails ? "TOTAL: %d FAIL\n" : "TOTAL: ALL PASS\n", fails);
  return fails ? 1 : 0;
}
