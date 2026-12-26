# RapidSeek

A high-performance, multithreaded file indexing and search engine built with **C++20** and the STL. RapidSeek indexes `.txt` documents in real time, supports Boolean queries (`AND`, `OR`, `NOT`), and ranks results using a TF-IDF relevance score over a thread-safe inverted index.

## Features

- **Inverted & Forward Indexing:** Maps normalized tokens to document IDs and term frequencies (`word -> docId -> tf`), while maintaining a forward index for clean incremental updates.
- **TF-IDF Relevance Ranking:** Scores matching documents using term frequency and smoothed inverse document frequency ($\log(1 + N / (1 + df))$).
- **Boolean Query Engine:** Supports case-insensitive `AND`, `OR`, and `NOT` operators (implicit `AND` between consecutive terms).
- **Live Background Watcher:** Automatically scans the target directory every 2 seconds using `std::filesystem::recursive_directory_iterator` and re-indexes modified or newly added `.txt` files.
- **Thread-Safe Concurrency:** Uses `std::shared_mutex` for concurrent reads during searches and exclusive locks during index updates.
- **IPC-Ready Protocol:** Communicates via standard input/output (`READY`, `TIME:<micros>`, `<path>|<score>`, `END`), making it easy to pair with a Python/Tkinter GUI or run directly from the terminal.

## Project Structure

```text
RapidSeek_Fixed/
├── CMakeLists.txt
├── README.md
├── src/
│   └── main.cpp
└── TestDocs/
    ├── doc1.txt
    ├── doc2.txt
    └── doc3.txt