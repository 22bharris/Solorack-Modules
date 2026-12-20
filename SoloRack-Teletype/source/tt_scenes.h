#ifndef TT_SCENES_H
#define TT_SCENES_H
#include "tt_ui.h"

/* A folder of Teletype scene .txt files. The folder is created on the first save. */
class TtDirStore : public TtSceneStore
{public:
	explicit TtDirStore(const std::string &dir);			/* dir with a trailing path separator, or without */
	std::vector<std::string> List();						/* *.txt names, sorted */
	bool Read(const std::string &name, std::vector<uint8_t> &data);
	bool Write(const std::string &name, const uint8_t *data, size_t size);
private:
	std::string dir_;
	static bool SafeName(const std::string &n);
};
#endif
