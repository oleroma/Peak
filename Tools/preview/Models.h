// The game's people and guns as Stage.h draws them. unpack.py turns the files of Assets into raw ones in a folder under /tmp,
// once for every state of a file, and here they are mapped into memory.
#pragma once

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "WeaponRig.h"

namespace Preview
{
using namespace PeakCore;

/** A file that stays in memory as it is on disk. */
class Mapped
{
public:
	explicit Mapped(const std::string& path)
	{
		const int file = open(path.c_str(), O_RDONLY);
		struct stat about;
		if (file < 0 || fstat(file, &about) != 0)
		{
			throw std::runtime_error("cannot read " + path);
		}
		Bytes = static_cast<size_t>(about.st_size);
		At = static_cast<const uint8_t*>(mmap(nullptr, Bytes, PROT_READ, MAP_PRIVATE, file, 0));
		close(file);
	}
	Mapped(const Mapped&) = delete;
	Mapped& operator=(const Mapped&) = delete;
	~Mapped() { munmap(const_cast<uint8_t*>(At), Bytes); }
	const uint8_t* Data() const { return At; }

private:
	const uint8_t* At = nullptr;
	size_t Bytes = 0;
};

/** Colour, roughness, bumps x and y, occlusion and metal (or the mask of hair), a byte each, with all mip levels. */
struct Texture
{
	std::shared_ptr<Mapped> File;
	int Size = 0, Levels = 0;
	size_t Start[16] = {};
};

struct Model
{
	enum Flag : uint32_t { TwoSided = 1, Masked = 2 };
	struct Part
	{
		std::string Name; // of the material in the file, up to 31 letters
		int From = 0, Count = 0, Texture = -1; // triangles
		uint32_t Flags = 0;
		float Color[3] = {1, 1, 1}, Rough = 1, Metal = 1; // times the texture
		int Moves = 0; // the GunPart it belongs to
	};
	std::vector<std::string> Bones;
	std::vector<std::array<float, 12>> Inverse; // from the mesh to the bone, row by row
	std::vector<Part> Parts;
	std::vector<Texture> Textures;
	std::vector<float> Points, Normals, Uv, Weights;
	std::vector<uint8_t> Joints;
	std::vector<uint32_t> Triangles;

	int Vertices() const { return static_cast<int>(Points.size() / 3); }
};

/** The folder with Assets: PEAK_ROOT, or the first above the current folder, or the one this file is in. */
inline std::string RootFolder()
{
	namespace fs = std::filesystem;
	const auto right = [](const fs::path& p) { return fs::exists(p / "Assets" / "Built" / "People"); };
	if (const char* given = std::getenv("PEAK_ROOT"))
	{
		return given;
	}
	for (fs::path p = fs::current_path(); p != p.root_path(); p = p.parent_path())
	{
		if (right(p))
		{
			return p.string();
		}
	}
	const fs::path here = fs::absolute(__FILE__).parent_path().parent_path().parent_path();
	if (right(here))
	{
		return here.string();
	}
	throw std::runtime_error("no folder with Assets/Built/People found: run it inside the repository or set PEAK_ROOT");
}

/** unpack.py lies beside this file. The compiler knows only the path it was given, which may start in another folder. */
inline std::filesystem::path Unpacker()
{
	namespace fs = std::filesystem;
	for (const fs::path& p : {fs::absolute(__FILE__).parent_path() / "unpack.py", fs::path(RootFolder()) / "Tools" / "preview" / "unpack.py"})
	{
		if (fs::exists(p))
		{
			return p;
		}
	}
	throw std::runtime_error("unpack.py is not found: compile with the whole path in -I or run it inside the repository");
}

/** Name is as in the manifests: "People/Crew", "Weapons/M4A1". */
inline Model LoadModel(const std::string& name)
{
	namespace fs = std::filesystem;
	const fs::path root = RootFolder();
	// Every state of the files has its own folder, so that changed models and other work trees are never mixed up.
	size_t mark = std::hash<std::string>{}(name);
	const auto count = [&mark](const fs::path& p)
	{
		std::error_code none;
		const auto time = fs::last_write_time(p, none).time_since_epoch().count();
		mark = mark * 1099511628211ull + static_cast<size_t>(time) + static_cast<size_t>(fs::file_size(p, none));
	};
	const std::string plain = name.substr(name.find('/') + 1);
	if (name.rfind("People/", 0) == 0)
	{
		std::vector<fs::path> files;
		for (const auto& entry : fs::directory_iterator(root / "Assets" / "Built" / name))
		{
			files.push_back(entry.path());
		}
		std::sort(files.begin(), files.end());
		std::for_each(files.begin(), files.end(), count);
	}
	else
	{
		count(root / "Assets" / "manifest" / "weapons.json");
		if (fs::exists(root / "Assets" / "Built" / (name + ".glb")))
		{
			count(root / "Assets" / "Built" / (name + ".glb"));
		}
	}
	const fs::path unpacker = Unpacker();
	count(unpacker);
	char folder[64];
	std::snprintf(folder, sizeof(folder), "-%016zx", mark);
	const char* kept = std::getenv("PEAK_PREVIEW_CACHE");
	const fs::path cache = fs::path(kept ? kept : "/tmp/peak_preview") / (plain + folder);
	if (!fs::exists(cache / "mesh.bin"))
	{
		const std::string command = "python3 -I '" + unpacker.string() + "' '" + root.string() + "' '" + name + "' '" + cache.string() + "'";
		if (std::system(command.c_str()) != 0)
		{
			throw std::runtime_error("could not unpack " + name);
		}
	}

	const Mapped file((cache / "mesh.bin").string());
	const uint8_t* at = file.Data();
	const auto read = [&at](auto& to, size_t bytes) { std::memcpy(&to, at, bytes); at += bytes; };
	const auto text = [&at](size_t bytes) { const std::string out(reinterpret_cast<const char*>(at)); at += bytes; return out; };
	const auto rows = [&at](auto& to, size_t length) { to.resize(length); std::memcpy(to.data(), at, length * sizeof(to[0])); at += length * sizeof(to[0]); };
	if (std::memcmp(at, "PEAKPRV1", 8) != 0)
	{
		throw std::runtime_error(cache.string() + " is not from unpack.py");
	}
	at += 8;
	uint32_t counts[5];
	read(counts, sizeof(counts));
	Model out;
	for (uint32_t bone = 0; bone < counts[0]; ++bone)
	{
		out.Bones.push_back(text(32));
		read(out.Inverse.emplace_back(), 48);
	}
	for (uint32_t index = 0; index < counts[1]; ++index)
	{
		Model::Part part;
		part.Name = text(32);
		const std::string moves = text(32);
		read(part.From, 4);
		read(part.Count, 4);
		read(part.Texture, 4);
		read(part.Flags, 4);
		read(part.Color, 12);
		read(part.Rough, 4);
		read(part.Metal, 4);
		// The names of the moving parts are the same for all guns of WeaponRig.h.
		part.Moves = moves == "Bolt" ? 1 : moves == "Magazine" ? 2 : moves == "Pump" ? 3 : moves == "Trigger" ? 4 : 0;
		out.Parts.push_back(part);
	}
	for (uint32_t index = 0; index < counts[4]; ++index)
	{
		Texture texture;
		texture.File = std::make_shared<Mapped>((cache / text(64)).string());
		read(texture.Size, 4);
		read(texture.Levels, 4);
		size_t start = 0;
		for (int level = 0; level < texture.Levels; ++level)
		{
			texture.Start[level] = start;
			start += static_cast<size_t>(texture.Size >> level) * static_cast<size_t>(texture.Size >> level) * 8;
		}
		out.Textures.push_back(texture);
	}
	const size_t vertices = counts[2];
	rows(out.Points, vertices * 3);
	rows(out.Normals, vertices * 3);
	rows(out.Uv, vertices * 2);
	rows(out.Joints, vertices * 4);
	rows(out.Weights, vertices * 4);
	rows(out.Triangles, static_cast<size_t>(counts[3]) * 3);
	return out;
}

/** The generated shape of a gun or of anything else in Core, without textures. */
inline void AddShape(Model& out, const ShapeMesh& mesh, int moves, const Vec3 (&colors)[8], const double (&rough)[8], const double (&metal)[8])
{
	const uint32_t first = static_cast<uint32_t>(out.Vertices());
	for (const ShapeVertex& v : mesh.Vertices)
	{
		for (const double value : {v.At.x, v.At.y, v.At.z})
		{
			out.Points.push_back(static_cast<float>(value));
		}
		for (const double value : {v.Normal.x, v.Normal.y, v.Normal.z})
		{
			out.Normals.push_back(static_cast<float>(value));
		}
		out.Uv.insert(out.Uv.end(), {0.f, 0.f});
		out.Weights.insert(out.Weights.end(), {1.f, 0.f, 0.f, 0.f});
		out.Joints.insert(out.Joints.end(), {0, 0, 0, 0});
	}
	for (const ShapeSection& section : mesh.Sections)
	{
		Model::Part part;
		const size_t slot = static_cast<size_t>(std::min(section.Slot, 7));
		part.From = static_cast<int>(out.Triangles.size() / 3);
		part.Count = static_cast<int>(section.Indices.size() / 3);
		part.Color[0] = static_cast<float>(colors[slot].x);
		part.Color[1] = static_cast<float>(colors[slot].y);
		part.Color[2] = static_cast<float>(colors[slot].z);
		part.Rough = static_cast<float>(rough[slot]);
		part.Metal = static_cast<float>(metal[slot]);
		part.Moves = moves;
		for (const int index : section.Indices)
		{
			out.Triangles.push_back(first + static_cast<uint32_t>(index));
		}
		out.Parts.push_back(part);
	}
}
}
