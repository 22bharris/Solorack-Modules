#include "../source/tt_scenes.h"
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
static int fails = 0;
#define CHECK(c, m) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", m, __LINE__); fails++; } } while (0)
int main() {
	char tmpl[] = "/tmp/ttscenesXXXXXX"; char *d = mkdtemp(tmpl); CHECK(d, "tmpdir");
	TtDirStore s(std::string(d) + "/Scenes");					// folder does not exist yet
	CHECK(s.List().empty(), "missing folder lists as empty");
	const uint8_t data[] = "hello"; 
	CHECK(s.Write("b.txt", data, 5) && s.Write("a.TXT", data, 5), "write creates the folder");
	std::vector<std::string> l = s.List(); CHECK(l.size() == 2 && l[0] == "a.TXT" && l[1] == "b.txt", "sorted .txt list");
	std::vector<uint8_t> back; CHECK(s.Read("b.txt", back) && back.size() == 5 && back[0] == 'h', "read back");
	CHECK(!s.Read("../etc/passwd", back) && !s.Read("x.bin", back) && !s.Write("..\\x.txt", data, 5) && !s.Write("c:evil.txt", data, 5), "path tricks and non-.txt names are refused");
	std::printf(fails ? "%d FAILED\n" : "all scene store tests passed\n", fails);
	return fails != 0;
}
