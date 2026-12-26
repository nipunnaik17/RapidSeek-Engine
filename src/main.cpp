#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

struct SearchResult {
    std::string filePath;
    double relevanceScore{};
    bool operator<(const SearchResult& other) const {
        return relevanceScore > other.relevanceScore;
    }
};

class InvertedIndex {
    // word -> document ID -> term frequency
    std::unordered_map<std::string, std::unordered_map<int, int>> invertedIndex;
    std::unordered_map<int, std::vector<std::string>> forwardIndex;
    std::unordered_map<int, std::string> docMap;
    std::unordered_map<std::string, int> pathMap;
    mutable std::shared_mutex rwMutex;
    int nextDocId = 1;

    static std::vector<std::string> tokenize(const std::string& text) {
        std::vector<std::string> tokens;
        std::string word;
        for (unsigned char c : text) {
            if (std::isalnum(c) || c == '_')
                word += static_cast<char>(std::tolower(c));
            else if (!word.empty()) {
                tokens.push_back(word);
                word.clear();
            }
        }
        if (!word.empty()) tokens.push_back(word);
        return tokens;
    }

    void removeOldTerms(int id) {
        auto f = forwardIndex.find(id);
        if (f == forwardIndex.end()) return;
        for (const auto& word : f->second) {
            auto it = invertedIndex.find(word);
            if (it != invertedIndex.end()) {
                it->second.erase(id);
                if (it->second.empty()) invertedIndex.erase(it);
            }
        }
    }

public:
    void addOrUpdateDocument(const std::string& filePath, const std::string& content) {
        auto tokens = tokenize(content);
        std::unordered_map<std::string, int> frequencies;
        for (const auto& token : tokens) ++frequencies[token];

        std::unique_lock<std::shared_mutex> lock(rwMutex);
        int id;
        auto existing = pathMap.find(filePath);
        if (existing != pathMap.end()) {
            id = existing->second;
            removeOldTerms(id);
        } else {
            id = nextDocId++;
            pathMap[filePath] = id;
            docMap[id] = filePath;
        }

        std::vector<std::string> uniqueWords;
        for (const auto& [word, frequency] : frequencies) {
            invertedIndex[word][id] = frequency;
            uniqueWords.push_back(word);
        }
        forwardIndex[id] = std::move(uniqueWords);
    }

    std::vector<SearchResult> search(const std::string& query) const {
        auto tokens = tokenize(query);
        if (tokens.empty()) return {};

        std::vector<std::vector<std::string>> groups(1);
        std::vector<std::string> excluded;
        bool nextNot = false;
        
        for (const auto& token : tokens) {
            if (token == "and") continue;
            if (token == "or") {
                if (!groups.back().empty()) groups.emplace_back();
                nextNot = false;
            } else if (token == "not") {
                nextNot = true;
            } else if (nextNot) {
                excluded.push_back(token);
                nextNot = false;
            } else {
                groups.back().push_back(token);
            }
        }

        std::shared_lock<std::shared_mutex> lock(rwMutex);
        if (docMap.empty()) return {};

        std::unordered_map<int, double> scores;
        const double totalDocs = static_cast<double>(docMap.size());

        for (const auto& group : groups) {
            if (group.empty()) continue;
            std::unordered_set<int> candidates;
            bool first = true;

            for (const auto& term : group) {
                auto termIt = invertedIndex.find(term);
                if (termIt == invertedIndex.end()) {
                    candidates.clear();
                    first = false;
                    break;
                }

                std::unordered_set<int> termDocs;
                for (const auto& [id, tf] : termIt->second) {
                    (void)tf;
                    termDocs.insert(id);
                }

                if (first) {
                    candidates = std::move(termDocs);
                    first = false;
                } else {
                    for (auto it = candidates.begin(); it != candidates.end();) {
                        if (!termDocs.contains(*it)) it = candidates.erase(it);
                        else ++it;
                    }
                }
            }

            for (int id : candidates) {
                double score = 0.0;
                for (const auto& term : group) {
                    const auto termIt = invertedIndex.find(term);
                    if (termIt == invertedIndex.end()) continue;
                    const auto docIt = termIt->second.find(id);
                    if (docIt == termIt->second.end()) continue;
                    const double df = static_cast<double>(termIt->second.size());
                    const double idf = std::log(1.0 + totalDocs / (1.0 + df));
                    score += docIt->second * idf;
                }
                scores[id] = std::max(scores[id], score);
            }
        }

        for (const auto& term : excluded) {
            auto it = invertedIndex.find(term);
            if (it != invertedIndex.end()) {
                for (const auto& [id, tf] : it->second) {
                    (void)tf;
                    scores.erase(id);
                }
            }
        }

        std::vector<SearchResult> results;
        for (const auto& [id, score] : scores) {
            auto pathIt = docMap.find(id);
            if (pathIt != docMap.end() && score > 0)
                results.push_back({pathIt->second, score});
        }
        std::sort(results.begin(), results.end());
        return results;
    }

    std::size_t getDocumentCount() const {
        std::shared_lock<std::shared_mutex> lock(rwMutex);
        return docMap.size();
    }
};

class Indexer {
    InvertedIndex& index;
    std::unordered_map<std::string, fs::file_time_type> timestamps;
    std::atomic<bool> running{false};
    std::thread watcher;
    std::string directory;

    static std::string readFile(const fs::path& path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) return {};
        std::ostringstream contents;
        contents << file.rdbuf();
        return contents.str();
    }

    void checkFile(const fs::directory_entry& entry) {
        if (!entry.is_regular_file() || entry.path().extension() != ".txt") return;
        const std::string path = entry.path().string();
        std::error_code ec;
        const auto stamp = fs::last_write_time(entry.path(), ec);
        if (ec) return;

        auto old = timestamps.find(path);
        if (old == timestamps.end() || old->second != stamp) {
            const std::string content = readFile(entry.path());
            if (!content.empty()) index.addOrUpdateDocument(path, content);
            timestamps[path] = stamp;
        }
    }

    void watch() {
        while (running.load()) {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            if (!running.load()) break;
            try {
                for (const auto& entry : fs::recursive_directory_iterator(
                         directory, fs::directory_options::skip_permission_denied))
                    checkFile(entry);
            } catch (const fs::filesystem_error& e) {
                std::cerr << "Watcher warning: " << e.what() << '\n';
            }
        }
    }

public:
    explicit Indexer(InvertedIndex& idx) : index(idx) {}
    ~Indexer() { stop(); }

    void start(const std::string& dir) {
        directory = dir;
        if (!fs::exists(directory) || !fs::is_directory(directory)) return;
        
        try {
            for (const auto& entry : fs::recursive_directory_iterator(
                     directory, fs::directory_options::skip_permission_denied))
                checkFile(entry);
        } catch (const fs::filesystem_error& e) {
            std::cerr << "Indexing warning: " << e.what() << '\n';
        }
        
        running = true;
        watcher = std::thread(&Indexer::watch, this);
    }

    void stop() {
        running = false;
        if (watcher.joinable()) watcher.join();
    }
};

int main() {
    try {
        const fs::path testDir = fs::current_path() / "TestDocs";
        fs::create_directories(testDir);
        
        // Create dummy files for testing
        const auto d1 = testDir / "doc1.txt";
        if (!fs::exists(d1)) std::ofstream(d1) << "C++ is a high-performance programming language. It supports multithreading.";
        const auto d2 = testDir / "doc2.txt";
        if (!fs::exists(d2)) std::ofstream(d2) << "Multithreading in C++20 is great. Concurrency makes programs fast.";
        const auto d3 = testDir / "doc3.txt";
        if (!fs::exists(d3)) std::ofstream(d3) << "Python is easier, but C++ has better execution latency and memory control.";

        InvertedIndex searchIndex;
        Indexer indexer(searchIndex);
        indexer.start(testDir.string());

        // Tell Python UI that the engine is ready
        std::cout << "READY\n" << std::flush;

        std::string query;
        // Listen for queries from Python UI
        while (true) {
            if (!std::getline(std::cin, query) || query == "exit") break;
            if (query.empty()) continue;

            const auto start = std::chrono::steady_clock::now();
            const auto results = searchIndex.search(query);
            const auto end = std::chrono::steady_clock::now();
            const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

            // Send metric data
            std::cout << "TIME:" << micros.count() << "\n";
            
            // Send results
            for (const auto& res : results) {
                std::cout << res.filePath << "|" << res.relevanceScore << "\n";
            }
            
            // Signal end of results for this query
            std::cout << "END\n" << std::flush;
        }
        
        indexer.stop();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
    return 0;
}