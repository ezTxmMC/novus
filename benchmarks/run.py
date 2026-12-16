#!/usr/bin/env python3
import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent
REPO = ROOT.parent
BUILD = ROOT / ".build"
REPEATS = 5

CATEGORIES = [
    ("runtime", "Runtime & Concurrency", "Process startup time and parallel multi-core OS thread scaling"),
    ("compute", "Numeric & Compute", "Tight arithmetic loops, recursion, linear algebra, and numerical simulations"),
    ("memory", "Data Structures & Memory", "Arrays, sorting, hash maps, graphs, and allocation-heavy object workloads"),
    ("text", "Text & Serialization", "String building, JSON/CSV processing, tokenization, and file word frequency"),
    ("web", "Web & Templating", "HTML escaping, component rendering, and server-side document assembly"),
    ("crypto", "Crypto & Hashing", "Cryptographic digests, CRC-32 checksums, and non-cryptographic hashing"),
]

WORKLOADS = [
    ("startup", "Process startup", "initialize runtime, print one line, exit", "runtime"),
    ("threads", "Parallel OS threads", "4 parallel workers summing 100 million arithmetic iterations total", "runtime"),
    ("fib", "Recursive Fibonacci", "fib(30) - function call overhead, nothing else", "compute"),
    ("loop", "Integer loop", "10 million iterations of add and modulo", "compute"),
    ("primes", "Primes by trial division", "counting primes below 200,000", "compute"),
    ("sieve", "Sieve of Eratosthenes", "boolean sieve counting primes up to 2,000,000", "compute"),
    ("mandelbrot", "Mandelbrot", "400x400 grid, 50 iterations - floating point", "compute"),
    ("matmul", "Matrix multiplication", "dense 200x200 floating-point matrix product", "compute"),
    ("nbody", "n-body", "five planets, one million integration steps - floating point on objects", "compute"),
    ("spectral", "Spectral norm", "ten power iterations over an implicit 500x500 matrix", "compute"),
    ("montecarlo", "Monte Carlo pi", "10 million deterministic Park-Miller darts estimating pi", "compute"),
    ("array", "Dynamic array", "two million appends, then a sum", "memory"),
    ("sort", "Sorting", "300,000 integers through the standard sort", "memory"),
    ("map", "Hash map", "300,000 string keys inserted and read back", "memory"),
    ("objects", "Object allocation", "one million small objects, then a field read", "memory"),
    ("bintree", "Binary trees", "allocate, walk and discard binary trees up to depth 15", "memory"),
    ("bfs", "Graph BFS", "breadth-first search over a 150,000-node sparse directed graph", "memory"),
    ("strings", "String building", "200,000 pieces, then split and join", "text"),
    ("json", "JSON round-trip", "serialize and parse 20,000 JSON records, sum active scores", "text"),
    ("csv", "CSV aggregation", "generate, parse and aggregate 100,000 CSV rows by department", "text"),
    ("wordfreq", "Word frequency", "read a file, count words, rank them", "text"),
    ("lexer", "Source tokenizer", "tokenize 100,000 lines into identifiers, numbers, strings and operators", "text"),
    ("html", "HTML escaping & SSR", "escape and render 50,000 HTML cards into one document", "web"),
    ("ssr_page", "Dashboard SSR", "render a 25,000-row escaped HTML dashboard table with badges and totals", "web"),
    ("sha256", "SHA-256 hashing", "compute 50,000 SHA-256 hex digests", "crypto"),
    ("crc32", "CRC-32 checksums", "compute 100,000 IEEE CRC-32 checksums over 128-byte payloads", "crypto"),
    ("fnv1a", "FNV-1a hashing", "hash 500,000 generated session keys with 64-bit FNV-1a", "crypto"),
]

# name -> (extension, how to build, how to run)
LANGUAGES = {
    "novus": {"ext": "nv", "label": "Novus"},
    "cpp": {"ext": "cpp", "label": "C++"},
    "rust": {"ext": "rs", "label": "Rust"},
    "go": {"ext": "go", "label": "Go"},
    "crystal": {"ext": "cr", "label": "Crystal"},
    "java": {"ext": "java", "label": "Java"},
    "node": {"ext": "js", "label": "Node.js"},
    "python": {"ext": "py", "label": "Python"},
}

JAVA_CLASS = {
    "startup": "Startup", "threads": "Threads", "fib": "Fib", "loop": "Loop",
    "primes": "Primes", "sieve": "Sieve", "mandelbrot": "Mandelbrot", "matmul": "MatMul",
    "nbody": "NBody", "spectral": "SpectralNorm", "montecarlo": "MonteCarlo",
    "array": "Arr", "sort": "Sort", "map": "MapB", "objects": "Obj",
    "bintree": "BinTree", "bfs": "Bfs", "strings": "Str", "json": "JsonB",
    "csv": "Csv", "wordfreq": "WordFreq", "lexer": "Lexer",
    "html": "Html", "ssr_page": "SsrPage",
    "sha256": "Sha256", "crc32": "Crc32", "fnv1a": "Fnv1a",
}

# Older Novus compilers measured next to the current one: name -> novusc path.
# Filled from --previous; the results carry them as "novus@<name>" with the
# same sources as "novus", marked `previous` so the site keeps them out of
# the wins and the colours.
PREVIOUS = {}


def tool(*candidates):
    for candidate in candidates:
        if candidate and (shutil.which(candidate) or Path(candidate).exists()):
            return candidate
    return None


RUSTC = tool(os.environ.get("RUSTC"), "rustc", *[str(p) for p in Path(os.environ.get(
    "RUSTUP_TOOLCHAINS", str(Path.home() / ".rustup/toolchains"))).glob("*/bin/rustc")])
NOVUSC = os.environ.get("NOVUSC", str(REPO / "build" / "novusc"))


def version_of(language):
    try:
        if language.startswith("novus@"):
            return version_of_command([PREVIOUS[language[6:]], "version"])
        commands = {
            "novus": [NOVUSC, "version"],
            "cpp": ["g++", "--version"],
            "rust": [RUSTC, "--version"],
            "go": ["go", "version"],
            "crystal": ["crystal", "--version"],
            "java": ["java", "-version"],
            "node": ["node", "--version"],
            "python": ["python3", "--version"],
        }[language]
        return version_of_command(commands)
    except Exception:
        return "unknown"


def version_of_command(commands):
    out = subprocess.run(commands, capture_output=True, text=True)
    return (out.stdout + out.stderr).strip().split("\n")[0]


def language_dir(language):
    """The source directory: previous Novus versions share novus/."""
    return "novus" if language.startswith("novus@") else language


def build(language, workload):
    """Returns the command to run, or None when the language is unavailable."""
    name = JAVA_CLASS[workload] if language == "java" else workload
    source = ROOT / language_dir(language) / f"{name}.{LANGUAGES[language_dir(language)]['ext']}"
    if not source.exists():
        return None
    out = BUILD / language.replace("@", "_")
    out.mkdir(parents=True, exist_ok=True)
    binary = out / workload

    if language.startswith("novus@"):
        subprocess.run([PREVIOUS[language[6:]], "build", str(source), "-o", str(binary)],
                       check=True, capture_output=True)
        return [str(binary)]
    if language == "novus":
        subprocess.run([NOVUSC, "build", str(source), "-o", str(binary)],
                       check=True, capture_output=True)
        return [str(binary)]
    if language == "cpp":
        subprocess.run(["g++", "-O2", "-std=c++20", "-pthread", str(source), "-o", str(binary)],
                       check=True, capture_output=True)
        return [str(binary)]
    if language == "rust":
        subprocess.run([RUSTC, "-O", str(source), "-o", str(binary)],
                       check=True, capture_output=True)
        return [str(binary)]
    if language == "go":
        subprocess.run(["go", "build", "-o", str(binary), str(source)],
                       check=True, capture_output=True)
        return [str(binary)]
    if language == "crystal":
        subprocess.run(["crystal", "build", "--release", "--no-debug", "-o", str(binary), str(source)],
                       check=True, capture_output=True)
        return [str(binary)]
    if language == "java":
        subprocess.run(["javac", "-d", str(out), str(source)], check=True, capture_output=True)
        return ["java", "-cp", str(out), JAVA_CLASS[workload]]
    if language == "node":
        return ["node", str(source)]
    if language == "python":
        return ["python3", str(source)]
    return None


MEASURE = BUILD / "measure"


def measure(command, cwd):
    """Best of REPEATS: wall clock in ms and peak RSS in MB, via measure.c."""
    best_time, best_rss, output = None, 0, ""
    for _ in range(REPEATS):
        result = subprocess.run([str(MEASURE)] + command, cwd=cwd, capture_output=True, text=True)
        if result.returncode != 0:
            raise RuntimeError(f"{command} exited with {result.returncode}")
        elapsed, rss = result.stderr.strip().split()[-2:]
        elapsed, rss = float(elapsed), int(rss) / 1024
        output = result.stdout.strip()
        if best_time is None or elapsed < best_time:
            best_time, best_rss = elapsed, rss
    return best_time, best_rss, output


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--only", help="run a single workload (or comma-separated list)")
    parser.add_argument("--category", help="run only workloads in one category")
    parser.add_argument("--langs", help="comma separated subset of languages")
    parser.add_argument("--previous", action="append", default=[],
                        help="NAME=PATH: an older novusc to measure as one more column (repeatable)")
    args = parser.parse_args()
    for spec in args.previous:
        name, _, path = spec.partition("=")
        if not name or not path:
            parser.error("--previous expects NAME=PATH")
        PREVIOUS[name] = path

    BUILD.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cc", "-O2", str(ROOT / "measure.c"), "-o", str(MEASURE)], check=True)

    only_set = set(args.only.split(",")) if args.only else None
    workloads = [
        w for w in WORKLOADS
        if (not only_set or w[0] in only_set)
        and (not args.category or w[3] == args.category)
    ]
    languages = args.langs.split(",") if args.langs else list(LANGUAGES)
    # an older compiler goes right after the current one
    for name in PREVIOUS:
        languages.insert(languages.index("novus") + 1 if "novus" in languages else len(languages), f"novus@{name}")

    # the word frequency benchmark needs an input file - build it deterministically
    words = ["alpha", "beta", "gamma", "delta", "epsilon", "zeta", "eta", "theta"]
    text = " ".join(words[(i * i + i // 3) % len(words)] for i in range(400_000))
    (ROOT / "input.txt").write_text(text + "\n")

    results = {"languages": {}, "categories": [], "workloads": [], "runs": {}}
    for cid, ctitle, cdesc in CATEGORIES:
        results["categories"].append({"id": cid, "title": ctitle, "description": cdesc})
    for language in languages:
        if language.startswith("novus@"):
            results["languages"][language] = {
                "label": f"Novus {language[6:]}",
                "version": version_of(language),
                "previous": True,
            }
            continue
        results["languages"][language] = {
            "label": LANGUAGES[language]["label"],
            "version": version_of(language),
        }
    for name, title, description, category in workloads:
        results["workloads"].append({
            "name": name, "title": title, "description": description, "category": category,
        })

    for name, title, _, _ in workloads:
        print(f"\n{title}")
        expected = None
        for language in languages:
            try:
                command = build(language, name)
                if command is None:
                    continue
                elapsed, rss, output = measure(command, ROOT)
            except subprocess.CalledProcessError as error:
                print(f"  {language:9} build failed: {error.stderr.decode()[:120]}")
                continue
            except Exception as error:
                print(f"  {language:9} {error}")
                continue
            if expected is None:
                expected = output
            agrees = output == expected
            results["runs"].setdefault(name, {})[language] = {
                "ms": round(elapsed, 2) if elapsed < 1.0 else round(elapsed, 1),
                "mb": round(rss, 1),
                "output": output, "agrees": agrees,
            }
            flag = "" if agrees else "  <-- DIFFERENT OUTPUT"
            print(f"  {language:9} {elapsed:8.1f} ms {rss:8.1f} MB  {output.splitlines()[0][:28]}{flag}")

    # A language whose toolchain is missing produced no run at all - leave it
    # out entirely instead of publishing an empty column.
    measured = {lang for runs in results["runs"].values() for lang in runs}
    skipped = [lang for lang in results["languages"] if lang not in measured]
    for lang in skipped:
        del results["languages"][lang]
    if skipped:
        print(f"\nno toolchain, not in results: {', '.join(skipped)}")

    (ROOT / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    print(f"\nwrote {ROOT / 'results.json'}")


if __name__ == "__main__":
    main()
