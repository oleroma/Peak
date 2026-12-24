// The people whose models and textures the game shows, read from the table in Assets/CREDITS.md.
#pragma once

#include <algorithm>
#include <string>
#include <vector>

namespace PeakCore
{
struct CreditLine
{
	std::string Title, Author, Licence, Link, Changes;
};

namespace CreditText
{
inline std::string Trimmed(const std::string& s)
{
	const size_t from = s.find_first_not_of(" \t\r"), to = s.find_last_not_of(" \t\r");
	return from == std::string::npos ? std::string() : s.substr(from, to - from + 1);
}

/** Splits [words](address). Without an address all of it is words. */
inline void Unlink(const std::string& cell, std::string& words, std::string& address)
{
	const size_t middle = cell.rfind("](");
	if (cell.empty() || cell.front() != '[' || cell.back() != ')' || middle == std::string::npos)
	{
		words = cell;
		address.clear();
		return;
	}
	words = cell.substr(1, middle - 1);
	address = cell.substr(middle + 2, cell.size() - middle - 3);
}
}

/** One line for each work, in the order of the table. What we made ourselves needs none. */
inline std::vector<CreditLine> ReadCredits(const std::string& text)
{
	using namespace CreditText;
	std::vector<CreditLine> lines;
	for (size_t at = 0; at < text.size();)
	{
		const size_t end = std::min(text.find('\n', at), text.size());
		const std::string row = Trimmed(text.substr(at, end - at));
		at = end + 1;
		std::vector<std::string> cells;
		for (size_t from = 1; !row.empty() && row.front() == '|' && from < row.size();)
		{
			const size_t to = std::min(row.find('|', from), row.size());
			cells.push_back(Trimmed(row.substr(from, to - from)));
			from = to + 1;
		}
		if (cells.size() != 5 || cells[0] == "Used as" || cells[0].rfind("---", 0) == 0)
		{
			continue;
		}
		CreditLine line;
		std::string licenceText;
		Unlink(cells[1], line.Title, line.Link);
		line.Author = cells[2];
		Unlink(cells[3], line.Licence, licenceText);
		line.Changes = cells[4] == "none" ? "" : cells[4];
		const bool ours = line.Link.rfind("http", 0) != 0;
		const bool known = std::any_of(lines.begin(), lines.end(), [&](const CreditLine& other) { return other.Title == line.Title && other.Link == line.Link; });
		if (!ours && !known)
		{
			lines.push_back(line);
		}
	}
	return lines;
}
}
