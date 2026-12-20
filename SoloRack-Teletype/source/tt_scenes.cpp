#include "tt_scenes.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <dirent.h>
#  include <sys/stat.h>
#endif

TtDirStore::TtDirStore(const std::string &dir) : dir_(dir)
{	if (!dir_.empty() && dir_[dir_.size() - 1] != '\\' && dir_[dir_.size() - 1] != '/')
		dir_ += "/";
}

// Only plain file names: no path separators, no "..", must end in .txt
bool TtDirStore::SafeName(const std::string &n)
{	if (n.size() < 5 || n.size() > 100) return false;
	if (n.find('/') != std::string::npos || n.find('\\') != std::string::npos) return false;
	if (n.find("..") != std::string::npos || n.find(':') != std::string::npos) return false;
	std::string ext = n.substr(n.size() - 4);
	for (size_t i = 0; i < ext.size(); i++) if (ext[i] >= 'A' && ext[i] <= 'Z') ext[i] += 32;
	return ext == ".txt";
}

std::vector<std::string> TtDirStore::List()
{	std::vector<std::string> out;
#ifdef _WIN32
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((dir_ + "*.txt").c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE)
	{	do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && SafeName(fd.cFileName)) out.push_back(fd.cFileName); }
		while (FindNextFileA(h, &fd));
		FindClose(h);
	}
#else
	DIR *d = opendir(dir_.c_str());
	if (d)
	{	while (struct dirent *e = readdir(d)) if (SafeName(e->d_name)) out.push_back(e->d_name);
		closedir(d);
	}
#endif
	std::sort(out.begin(), out.end());
	return out;
}

bool TtDirStore::Read(const std::string &name, std::vector<uint8_t> &data)
{	if (!SafeName(name)) return false;
	FILE *f = fopen((dir_ + name).c_str(), "rb");
	if (!f) return false;
	data.clear();
	uint8_t buf[4096]; size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
	{	data.insert(data.end(), buf, buf + n);
		if (data.size() > 1024 * 1024) { fclose(f); return false; }		/* a scene is a few KB; refuse anything silly */
	}
	fclose(f);
	return true;
}

bool TtDirStore::Write(const std::string &name, const uint8_t *data, size_t size)
{	if (!SafeName(name)) return false;
#ifdef _WIN32
	CreateDirectoryA(dir_.c_str(), NULL);
#else
	mkdir(dir_.c_str(), 0755);
#endif
	FILE *f = fopen((dir_ + name).c_str(), "wb");
	if (!f) return false;
	bool ok = fwrite(data, 1, size, f) == size;
	return fclose(f) == 0 && ok;
}
