#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

using Record = std::map<std::string, std::string>;
using ValueIndex = std::unordered_map<std::string, std::vector<std::size_t>>;
using Indexes = std::unordered_map<std::string, ValueIndex>;

enum class CommandType {
    Insert, SelectAll, SelectWhere, UpdateWhere, DeleteWhere,
    Index, Benchmark, Help, Quit, Invalid
};

struct Command {
    CommandType type = CommandType::Invalid;
    Record fields;
    std::string whereKey, whereValue, updateKey, updateValue, error;
    std::size_t benchmarkCount = 100000;
};

std::string trim(const std::string& value) {
    const std::string ws = " \t\r\n";
    const auto first = value.find_first_not_of(ws);
    if (first == std::string::npos) return "";
    return value.substr(first, value.find_last_not_of(ws) - first + 1);
}

std::string upper(const std::string& value) {
    std::string result = value;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) {
                       return static_cast<char>(std::toupper(c));
                   });
    return result;
}

std::vector<std::string> splitTokens(const std::string& line) {
    std::vector<std::string> tokens;
    std::string token;
    bool quoted = false;

    for (char ch : line) {
        if (ch == '"') {
            quoted = !quoted;
            token += ch;
        } else if ((ch == ' ' || ch == '\t') && !quoted) {
            if (!token.empty()) {
                tokens.push_back(token);
                token.clear();
            }
        } else {
            token += ch;
        }
    }

    if (!token.empty()) tokens.push_back(token);
    return tokens;
}

bool parseField(const std::string& token, std::string& key,
                std::string& value) {
    const auto equals = token.find('=');
    if (equals == std::string::npos) return false;

    key = trim(token.substr(0, equals));
    value = trim(token.substr(equals + 1));

    if (key.empty() || value.empty()) return false;

    if (value.front() == '"') {
        if (value.size() < 2 || value.back() != '"') return false;
        value = value.substr(1, value.size() - 2);
    } else if (value.find('"') != std::string::npos) {
        return false;
    }

    return !value.empty();
}

Command parseCommand(const std::string& line) {
    Command c;
    const auto t = splitTokens(trim(line));

    if (t.empty()) {
        c.error = "Empty command.";
        return c;
    }

    const std::string name = upper(t[0]);

    if (name == "HELP" || name == "QUIT") {
        if (t.size() != 1) {
            c.error = name + " does not take any arguments.";
            return c;
        }
        c.type = name == "HELP" ? CommandType::Help : CommandType::Quit;
        return c;
    }

    if (name == "INSERT") {
        if (t.size() < 2) {
            c.error = "INSERT needs at least one key=value pair.";
            return c;
        }

        for (std::size_t i = 1; i < t.size(); ++i) {
            std::string k, v;
            if (!parseField(t[i], k, v)) {
                c.error = "Invalid field '" + t[i] + "'. Use key=value.";
                return c;
            }
            if (c.fields.count(k)) {
                c.error = "Repeated field '" + k + "' in this record.";
                return c;
            }
            c.fields[k] = v;
        }

        c.type = CommandType::Insert;
        return c;
    }

    if (name == "SELECT") {
        if (t.size() == 2 && upper(t[1]) == "ALL") {
            c.type = CommandType::SelectAll;
            return c;
        }

        if (t.size() == 3 && upper(t[1]) == "WHERE" &&
            parseField(t[2], c.whereKey, c.whereValue)) {
            c.type = CommandType::SelectWhere;
            return c;
        }

        c.error = "Use SELECT ALL or SELECT WHERE field=value.";
        return c;
    }

    if (name == "UPDATE" && t.size() == 5 &&
        upper(t[1]) == "WHERE" && upper(t[3]) == "SET" &&
        parseField(t[2], c.whereKey, c.whereValue) &&
        parseField(t[4], c.updateKey, c.updateValue)) {
        c.type = CommandType::UpdateWhere;
        return c;
    }

    if (name == "UPDATE") {
        c.error = "Use UPDATE WHERE field=value SET field=value.";
        return c;
    }

    if (name == "DELETE" && t.size() == 3 &&
        upper(t[1]) == "WHERE" &&
        parseField(t[2], c.whereKey, c.whereValue)) {
        c.type = CommandType::DeleteWhere;
        return c;
    }

    if (name == "DELETE") {
        c.error = "Use DELETE WHERE field=value.";
        return c;
    }

    if (name == "INDEX" && t.size() == 2) {
        c.whereKey = t[1];
        c.type = CommandType::Index;
        return c;
    }

    if (name == "INDEX") {
        c.error = "Use INDEX field.";
        return c;
    }

    if (name == "BENCHMARK" && (t.size() == 1 || t.size() == 2)) {
        if (t.size() == 2) {
            try {
                std::size_t used = 0;
                const unsigned long long n = std::stoull(t[1], &used);
                if (used != t[1].size() || n < 1000 || n > 5000000)
                    throw std::exception();
                c.benchmarkCount = static_cast<std::size_t>(n);
            } catch (...) {
                c.error = "BENCHMARK count must be from 1000 to 5000000.";
                return c;
            }
        }

        c.type = CommandType::Benchmark;
        return c;
    }

    if (name == "BENCHMARK") {
        c.error = "Use BENCHMARK [record-count].";
        return c;
    }

    c.error = "Unknown command. Type HELP to see the commands.";
    return c;
}

void addToIndex(Indexes& indexes, const std::string& field,
                const std::string& value, std::size_t pos) {
    auto& positions = indexes[field][value];
    positions.insert(std::lower_bound(positions.begin(), positions.end(), pos),
                     pos);
}

void removeFromIndex(Indexes& indexes, const std::string& field,
                     const std::string& value, std::size_t pos) {
    auto index = indexes.find(field);
    if (index == indexes.end()) return;

    auto entry = index->second.find(value);
    if (entry == index->second.end()) return;

    auto& positions = entry->second;
    positions.erase(std::lower_bound(positions.begin(), positions.end(), pos));

    if (positions.empty()) index->second.erase(entry);
}

void buildIndex(const std::string& field, const std::vector<Record>& table,
                Indexes& indexes) {
    ValueIndex rebuilt;

    for (std::size_t i = 0; i < table.size(); ++i) {
        auto f = table[i].find(field);
        if (f != table[i].end()) rebuilt[f->second].push_back(i);
    }

    indexes[field] = std::move(rebuilt);
}

void rebuildIndexes(const std::vector<Record>& table, Indexes& indexes) {
    for (auto& index : indexes) {
        ValueIndex rebuilt;

        for (std::size_t i = 0; i < table.size(); ++i) {
            auto f = table[i].find(index.first);
            if (f != table[i].end()) rebuilt[f->second].push_back(i);
        }

        index.second = std::move(rebuilt);
    }
}

std::vector<std::size_t> matchingPositions(
    const std::vector<Record>& table, const Indexes& indexes,
    const std::string& key, const std::string& value) {
    auto index = indexes.find(key);

    if (index != indexes.end()) {
        auto found = index->second.find(value);
        return found == index->second.end()
                   ? std::vector<std::size_t>()
                   : found->second;
    }

    std::vector<std::size_t> positions;
    for (std::size_t i = 0; i < table.size(); ++i) {
        auto f = table[i].find(key);
        if (f != table[i].end() && f->second == value)
            positions.push_back(i);
    }

    return positions;
}

void printHelp() {
    std::cout
        << "Available commands:\n"
        << "  INSERT key=value ...                      (add a record)\n"
        << "  SELECT ALL                                (show all records)\n"
        << "  SELECT WHERE field=value                  (show matching records)\n"
        << "  UPDATE WHERE field=value SET field=value  (change matching records)\n"
        << "  DELETE WHERE field=value                  (remove matching records)\n"
        << "  INDEX field                               (build an index; multiple fields supported)\n"
        << "  BENCHMARK [record-count]                  (compare indexed and scan lookups)\n"
        << "  HELP / QUIT\n"
        << "Use double quotes for values with spaces. Default index: name.\n";
}

void printRecords(const std::vector<Record>& records,
                  const std::string& emptyMessage = "No records yet.") {
    if (records.empty()) {
        std::cout << emptyMessage << '\n';
        return;
    }

    std::set<std::string> columnSet;
    for (const auto& record : records)
        for (const auto& field : record)
            columnSet.insert(field.first);

    std::vector<std::string> columns(columnSet.begin(), columnSet.end());
    std::vector<std::size_t> widths;

    for (const auto& column : columns) {
        std::size_t width = column.size();
        for (const auto& record : records) {
            auto f = record.find(column);
            width = std::max(width, f == record.end()
                                        ? std::size_t(1)
                                        : f->second.size());
        }
        widths.push_back(width);
    }

    for (std::size_t i = 0; i < columns.size(); ++i)
        std::cout << "| " << std::left
                  << std::setw(static_cast<int>(widths[i]))
                  << columns[i] << ' ';
    std::cout << "|\n";

    for (auto width : widths)
        std::cout << "+-" << std::string(width, '-') << '-';
    std::cout << "+\n";

    for (const auto& record : records) {
        for (std::size_t i = 0; i < columns.size(); ++i) {
            auto f = record.find(columns[i]);
            const std::string v =
                f == record.end() ? "-" : f->second;
            std::cout << "| " << std::left
                      << std::setw(static_cast<int>(widths[i]))
                      << v << ' ';
        }
        std::cout << "|\n";
    }
}

std::string escapeField(const std::string& value) {
    std::string out;
    for (char ch : value) {
        if (ch == '\\') out += "\\\\";
        else if (ch == ';') out += "\\;";
        else if (ch == '=') out += "\\=";
        else if (ch == '\n') out += "\\n";
        else if (ch == '\r') out += "\\r";
        else out += ch;
    }
    return out;
}

std::string unescapeField(const std::string& value) {
    std::string out;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            ++i;
            if (value[i] == 'n') out += '\n';
            else if (value[i] == 'r') out += '\r';
            else out += value[i];
        } else {
            out += value[i];
        }
    }
    return out;
}

std::vector<std::string> splitSavedFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool escaped = false;

    for (char ch : line) {
        if (escaped) {
            field += '\\';
            field += ch;
            escaped = false;
        } else if (ch == '\\') {
            escaped = true;
        } else if (ch == ';') {
            fields.push_back(field);
            field.clear();
        } else {
            field += ch;
        }
    }

    if (escaped) field += '\\';
    fields.push_back(field);
    return fields;
}

std::size_t findSavedEquals(const std::string& field) {
    bool escaped = false;

    for (std::size_t i = 0; i < field.size(); ++i) {
        if (escaped) escaped = false;
        else if (field[i] == '\\') escaped = true;
        else if (field[i] == '=') return i;
    }

    return std::string::npos;
}

bool saveTable(const std::string& path, const std::vector<Record>& table) {
    std::ofstream out(path.c_str());
    if (!out) return false;

    for (const auto& record : table) {
        bool first = true;
        for (const auto& field : record) {
            if (!first) out << ';';
            out << escapeField(field.first) << '='
                << escapeField(field.second);
            first = false;
        }
        out << '\n';
    }

    return static_cast<bool>(out);
}

std::size_t loadTable(const std::string& path, std::vector<Record>& table) {
    std::ifstream in(path.c_str());
    if (!in) return 0;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;

        Record record;
        bool valid = true;

        for (const auto& saved : splitSavedFields(line)) {
            auto eq = findSavedEquals(saved);
            if (eq == std::string::npos) {
                valid = false;
                break;
            }

            std::string key = unescapeField(saved.substr(0, eq));
            std::string value = unescapeField(saved.substr(eq + 1));

            if (key.empty() || record.count(key)) {
                valid = false;
                break;
            }

            record[key] = value;
        }

        if (valid && !record.empty()) table.push_back(std::move(record));
    }

    return table.size();
}

void runBenchmark(std::size_t count) {
    std::vector<Record> demo;
    demo.reserve(count);
    ValueIndex index;

    for (std::size_t i = 0; i < count; ++i) {
        const std::string name = "person" + std::to_string(i);
        demo.push_back({{"name", name},
                        {"group", std::to_string(i % 50)}});
        index[name].push_back(i);
    }

    const std::string target = "person" + std::to_string(count - 1);
    volatile std::size_t sink = 0;

    const auto scanStart = std::chrono::high_resolution_clock::now();
    for (int repeat = 0; repeat < 1000; ++repeat) {
        for (const auto& record : demo) {
            auto f = record.find("name");
            if (f != record.end() && f->second == target) ++sink;
        }
    }
    const auto scanEnd = std::chrono::high_resolution_clock::now();

    const auto indexStart = std::chrono::high_resolution_clock::now();
    for (int repeat = 0; repeat < 1000; ++repeat) {
        auto f = index.find(target);
        if (f != index.end()) sink += f->second.size();
    }
    const auto indexEnd = std::chrono::high_resolution_clock::now();

    const auto scanUs =
        std::chrono::duration_cast<std::chrono::microseconds>(
            scanEnd - scanStart).count();
    const auto indexUs =
        std::chrono::duration_cast<std::chrono::microseconds>(
            indexEnd - indexStart).count();

    std::cout << "Benchmark dataset: " << count
              << " generated records; 1000 lookups.\n"
              << "Linear scan: " << scanUs << " us\n"
              << "Indexed lookup: " << indexUs << " us\n"
              << "Speedup: "
              << (indexUs == 0 ? 0.0
                               : static_cast<double>(scanUs) / indexUs)
              << "x (timings vary by computer)\n";
}

int main() {
    const std::string savePath = "datavault.txt";
    std::vector<Record> table;
    Indexes indexes;

    const std::size_t loaded = loadTable(savePath, table);
    buildIndex("name", table, indexes);

    std::string line;
    std::cout << "------DATAVAULT IN-MEMORY TABLE------\n"
              << "Type HELP for commands.\n"
              << "Loaded " << loaded << " record(s) from "
              << savePath << ".\n"
              << "Indexed field: name\n";

    while (true) {
        std::cout << "> ";

        if (!std::getline(std::cin, line)) {
            std::cout << '\n'
                      << (saveTable(savePath, table)
                              ? "Data saved. Goodbye.\n"
                              : "Error: could not save data. Goodbye.\n");
            break;
        }

        Command c = parseCommand(line);

        if (c.type == CommandType::Invalid) {
            if (!c.error.empty())
                std::cout << "Error: " << c.error << '\n';
            continue;
        }

        if (c.type == CommandType::Help) {
            printHelp();
        } else if (c.type == CommandType::Quit) {
            std::cout << (saveTable(savePath, table)
                              ? "Data saved. Goodbye.\n"
                              : "Error: could not save data. Goodbye.\n");
            break;
        } else if (c.type == CommandType::Insert) {
            const std::size_t pos = table.size();
            table.push_back(c.fields);

            for (const auto& index : indexes) {
                auto f = c.fields.find(index.first);
                if (f != c.fields.end())
                    addToIndex(indexes, index.first, f->second, pos);
            }

            std::cout << "RECORD INSERTED!\n";
        } else if (c.type == CommandType::SelectAll) {
            printRecords(table);
        } else if (c.type == CommandType::SelectWhere) {
            const auto positions = matchingPositions(
                table, indexes, c.whereKey, c.whereValue);
            std::vector<Record> results;
            results.reserve(positions.size());

            for (auto pos : positions)
                if (pos < table.size()) results.push_back(table[pos]);

            std::cout << (indexes.count(c.whereKey)
                              ? "(indexed lookup)\n"
                              : "(linear scan)\n");
            printRecords(results, "No matching records.");
        } else if (c.type == CommandType::Index) {
            buildIndex(c.whereKey, table, indexes);
            std::cout << "Index built for '" << c.whereKey << "' ("
                      << indexes[c.whereKey].size()
                      << " distinct value(s)).\n";
        } else if (c.type == CommandType::Benchmark) {
            runBenchmark(c.benchmarkCount);
        } else if (c.type == CommandType::UpdateWhere) {
            const auto positions = matchingPositions(
                table, indexes, c.whereKey, c.whereValue);
            std::size_t updated = 0;

            for (auto pos : positions) {
                auto old = table[pos].find(c.updateKey);
                if (old != table[pos].end())
                    removeFromIndex(indexes, c.updateKey, old->second, pos);

                table[pos][c.updateKey] = c.updateValue;

                if (indexes.count(c.updateKey))
                    addToIndex(indexes, c.updateKey, c.updateValue, pos);

                ++updated;
            }

            std::cout << updated << " record(s) updated.\n";
        } else if (c.type == CommandType::DeleteWhere) {
            const auto positions = matchingPositions(
                table, indexes, c.whereKey, c.whereValue);
            std::vector<bool> remove(table.size(), false);

            for (auto pos : positions) remove[pos] = true;

            std::vector<Record> remaining;
            remaining.reserve(table.size() - positions.size());

            for (std::size_t i = 0; i < table.size(); ++i)
                if (!remove[i]) remaining.push_back(std::move(table[i]));

            const std::size_t deleted = positions.size();
            table.swap(remaining);
            rebuildIndexes(table, indexes);

            std::cout << deleted << " record(s) deleted.\n";
        }

        if (c.type != CommandType::Quit)
            std::cout << "Enter a new command----(Input HELP for command list)\n";
    }

    return 0;
}