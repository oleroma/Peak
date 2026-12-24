#include "Check.h"
#include "Credits.h"

#include <fstream>
#include <sstream>

using namespace PeakCore;

int main()
{
	const std::vector<CreditLine> few = ReadCredits(
		"# Credits\n\n| Used as | Work | Author | Licence | Changes |\n| --- | --- | --- | --- | --- |\r\n"
		"| A/Bed | [Bed (old)](https://a.example/x) | Somebody, else | [CC-BY-4.0](https://l.example/) | smaller |\r\n"
		"| A/Bed2 | [Bed (old)](https://a.example/x) | Somebody, else | [CC-BY-4.0](https://l.example/) | smaller |\n"
		"| A/Own | [Shelf](Tools/shapes.py) | Peak | [CC0-1.0](https://l.example/) | none |\n"
		"| A/Last | [Wall](https://b.example/) | Third | [CC0-1.0](https://l.example/) | none |");
	EXPECT(few.size() == 2); // the same work once, our own not at all
	EXPECT(few[0].Title == "Bed (old)" && few[0].Author == "Somebody, else" && few[0].Licence == "CC-BY-4.0");
	EXPECT(few[0].Link == "https://a.example/x" && few[0].Changes == "smaller");
	EXPECT(few[1].Title == "Wall" && few[1].Changes.empty());
	EXPECT(ReadCredits("").empty() && ReadCredits("|\n||\n| a | b |").empty());

	// The real list: whoever asks to be named is.
	std::ifstream file(PEAK_CREDITS);
	std::stringstream all;
	all << file.rdbuf();
	const std::vector<CreditLine> real = ReadCredits(all.str());
	EXPECT(real.size() > 20);
	size_t named = 0;
	for (const CreditLine& line : real)
	{
		EXPECT(!line.Title.empty() && !line.Author.empty() && !line.Licence.empty() && line.Link.rfind("http", 0) == 0);
		named += line.Licence == "CC-BY-4.0" ? 1 : 0;
	}
	EXPECT(named > 5);
	std::printf("%d works, %d ask to be named\n", static_cast<int>(real.size()), static_cast<int>(named));
	return Report();
}
