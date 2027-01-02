"""Downloads the models and textures that Assets/manifest lists, and checks that each file is the expected one.

    python Tools/assets/fetch.py            download what is missing
    python Tools/assets/fetch.py --check    only say what is missing or wrong
    python Tools/assets/fetch.py --credits  write Assets/CREDITS.md from the manifests

It needs nothing but Python 3, so the Python inside Unreal runs it too. Downloads go to Assets/Downloaded, which
git ignores. Every address names a commit and every file a SHA-256, so the result is the same on every machine.
"""
import argparse
import hashlib
import json
import pathlib
import sys
import urllib.request
from concurrent.futures import ThreadPoolExecutor

ROOT = pathlib.Path(__file__).resolve().parents[2]
MANIFESTS = ROOT / "Assets" / "manifest"
DOWNLOADED = ROOT / "Assets" / "Downloaded"
LICENCES = {
    "CC0-1.0": "https://creativecommons.org/publicdomain/zero/1.0/",
    "MIT": "https://opensource.org/license/mit",
    "CC-BY-4.0": "https://creativecommons.org/licenses/by/4.0/",
    "CC-BY-2.0": "https://creativecommons.org/licenses/by/2.0/",
    # Only for a file beside the game, never for one in the repository.
    "CMU mocap terms": "https://mocap.cs.cmu.edu/",
    # Only for the motion model beside the game, never for a file in the repository.
    "NVIDIA Open Model Agreement": "https://www.nvidia.com/en-us/agreements/enterprise-software/nvidia-open-model-agreement/",
}
OWN = "none granted"  # made for this game, and nobody else may use it
REQUIRED = ("id", "kind", "title", "author", "licence", "source", "files")


def entries():
    """Every asset of every manifest, checked for what the game and the credits need."""
    found, seen = [], set()
    for manifest in sorted(MANIFESTS.glob("*.json")):
        for entry in json.loads(manifest.read_text(encoding="utf-8")):
            missing = [key for key in REQUIRED if key not in entry]
            if missing:
                raise ValueError(f"{manifest.name}: {entry.get('id', '?')} has no {', '.join(missing)}")
            if entry["licence"] not in LICENCES and entry["licence"] != OWN:
                raise ValueError(f"{entry['id']}: licence {entry['licence']} is not one we accept")
            if entry["id"] in seen:
                raise ValueError(f"{entry['id']} is listed twice")
            seen.add(entry["id"])
            found.append(entry)
    return found


def place_of(file):
    """Where a file is on disk. Files with an address are downloaded, the others are part of the repository."""
    base = DOWNLOADED if "url" in file else ROOT / "Assets" / "Built"
    path = (base / file["path"]).resolve()
    if not path.is_relative_to(base.resolve()):
        raise ValueError(f"{file['path']} leaves its folder")
    return path


def is_right(file):
    path = place_of(file)
    return path.is_file() and hashlib.sha256(path.read_bytes()).hexdigest() == file["sha256"]


def fetch(file):
    """None when the file is there and right, else what is wrong."""
    if is_right(file):
        return None
    if "url" not in file:
        return f"{file['path']} is missing or changed (it belongs to the repository; with Git LFS, run git lfs pull)"
    try:
        with urllib.request.urlopen(file["url"], timeout=120) as answer:
            data = answer.read()
    except OSError as error:
        return f"{file['path']}: {error}"
    if hashlib.sha256(data).hexdigest() != file["sha256"]:
        return f"{file['path']}: the download is not the expected file"
    path = place_of(file)
    path.parent.mkdir(parents=True, exist_ok=True)
    partial = path.with_name(path.name + ".part")
    partial.write_bytes(data)
    partial.replace(path)
    return None


def fetch_all(found):
    """Returns the problems. An asset with a problem is left out of the game, the rest still work."""
    files = {file["path"]: file for entry in found for file in entry["files"]}
    with ThreadPoolExecutor(8) as pool:
        return [problem for problem in pool.map(fetch, files.values()) if problem]


def credits(found):
    lines = ["# Credits", "", "Made by `Tools/assets/fetch.py --credits` from `Assets/manifest`. Do not edit by hand.", "",
             "| Used as | Work | Author | Licence | Changes |", "| --- | --- | --- | --- | --- |"]
    for entry in sorted(found, key=lambda entry: entry["id"]):
        licence = entry["licence"] if entry["licence"] == OWN else f"[{entry['licence']}]({LICENCES[entry['licence']]})"
        lines.append(f"| {entry['id']} | [{entry['title']}]({entry['source']}) | {entry['author']} | {licence} | {entry.get('changes', 'none')} |")
    # An asset put together from several works names every one of them, and where the copy that was used came from.
    parts = {}
    for entry in found:
        for part in entry.get("sources", []):
            parts.setdefault(tuple(part[key] for key in ("title", "author", "licence", "source", "taken_from")), []).append(entry["id"])
    if parts:
        lines += ["", "## Works inside the assets above", "", "| Work | Author | Licence | Used in | Taken from |", "| --- | --- | --- | --- | --- |"]
    for (title, author, licence, source, taken), used in sorted(parts.items()):
        if licence not in LICENCES:
            raise ValueError(f"{title}: licence {licence} is not one we accept")
        lines.append(f"| [{title}]({source}) | {author} | [{licence}]({LICENCES[licence]}) | {', '.join(sorted(used))} | {taken} |")
    # MIT asks for its text and the copyright line in every copy, and this file goes along with the game.
    for (title, _, licence, _, _), _ in sorted(parts.items()):
        if licence == "MIT":
            text = (ROOT / "Assets" / "licences" / f"{title}.txt").read_text(encoding="utf-8").strip()
            lines += ["", f"## Licence of {title}", "", *text.splitlines()]
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--credits", action="store_true")
    options = parser.parse_args()
    found = entries()
    if options.credits:
        (ROOT / "Assets" / "CREDITS.md").write_text(credits(found), encoding="utf-8", newline="\n")
        return 0
    if options.check:
        problems = [f"{file['path']} is missing or wrong" for entry in found for file in entry["files"] if not is_right(file)]
    else:
        problems = fetch_all(found)
    for problem in problems:
        print(problem, file=sys.stderr)
    print(f"{len(found)} assets, {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
