#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

using Record = std::map<std::string, std::string>;

enum class CommandType {
    Insert,
    SelectAll,
    SelectWhere,
    UpdateWhere,
    DeleteWhere,
    Help,
    Quit,
    Invalid
};

struct Command {
    CommandType type = CommandType::Invalid;
    Record fields;
    std::string whereKey;
    std::string whereValue;
    std::string updateKey;
    std::string updateValue;
    std::string error;
};

std::string trim(const std::string& value) {
    const std::string whitespace = " \t\r\n";
    const std::size_t first = value.find_first_not_of(whitespace);

    if (first == std::string::npos) {
        return "";
    }

    const std::size_t last = value.find_last_not_of(whitespace);
    return value.substr(first, last - first + 1);
}

std::string upper(const std::string& value) {
    std::string result = value;

    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char ch) {
                       return static_cast<char>(std::toupper(ch));
                   });

    return result;
}

std::vector<std::string> splitTokens(const std::string& line) {
    std::vector<std::string> tokens;
    std::string token;
    bool inQuotes = false;

    for (char ch : line) {
        if (ch == '"') {
            inQuotes = !inQuotes;
            token += ch;
        } else if ((ch == ' ' || ch == '\t') && !inQuotes) {
            if (!token.empty()) {
                tokens.push_back(token);
                token.clear();
            }
        } else {
            token += ch;
        }
    }

    if (!token.empty()) {
        tokens.push_back(token);
    }

    return tokens;
}

bool parseField(const std::string& token, std::string& key,
                std::string& value) {
    const std::size_t equals = token.find('=');

    if (equals == std::string::npos) {
        return false;
    }

    key = trim(token.substr(0, equals));
    value = trim(token.substr(equals + 1));

    if (key.empty() || value.empty()) {
        return false;
    }

    if (value.front() == '"') {
        if (value.size() < 2 || value.back() != '"') {
            return false;
        }
        value = value.substr(1, value.size() - 2);
    } else if (value.find('"') != std::string::npos) {
        return false;
    }

    return !value.empty();
}

bool parseCondition(const std::string& token, std::string& key,
                    std::string& value) {
    return parseField(token, key, value);
}

Command parseCommand(const std::string& line) {
    Command command;
    const std::vector<std::string> tokens = splitTokens(trim(line));

    if (tokens.empty()) {
        command.error = "Empty command.";
        return command;
    }

    const std::string name = upper(tokens[0]);

    if (name == "HELP" || name == "QUIT") {
        if (tokens.size() != 1) {
            command.error = name + " does not take any arguments.";
            return command;
        }

        command.type = name == "HELP" ? CommandType::Help : CommandType::Quit;
        return command;
    }

    if (name == "INSERT") {
        if (tokens.size() < 2) {
            command.error = "INSERT needs at least one key=value pair.";
            return command;
        }

        for (std::size_t i = 1; i < tokens.size(); ++i) {
            std::string key;
            std::string value;

            if (!parseField(tokens[i], key, value)) {
                command.error =
                    "Invalid field '" + tokens[i] + "'. Use key=value.";
                return command;
            }

            if (command.fields.find(key) != command.fields.end()) {
                command.error = "Repeated field '" + key + "' in this record.";
                return command;
            }

            command.fields[key] = value;
        }

        command.type = CommandType::Insert;
        return command;
    }

    if (name == "SELECT") {
        if (tokens.size() == 2 && upper(tokens[1]) == "ALL") {
            command.type = CommandType::SelectAll;
            return command;
        }

        if (tokens.size() == 3 && upper(tokens[1]) == "WHERE" &&
            parseCondition(tokens[2], command.whereKey, command.whereValue)) {
            command.type = CommandType::SelectWhere;
            return command;
        }

        command.error = "Use SELECT ALL or SELECT WHERE field=value.";
        return command;
    }

    if (name == "UPDATE") {
        if (tokens.size() == 5 && upper(tokens[1]) == "WHERE" &&
            upper(tokens[3]) == "SET" &&
            parseCondition(tokens[2], command.whereKey, command.whereValue) &&
            parseField(tokens[4], command.updateKey, command.updateValue)) {
            command.type = CommandType::UpdateWhere;
            return command;
        }

        command.error = "Use UPDATE WHERE field=value SET field=value.";
        return command;
    }

    if (name == "DELETE") {
        if (tokens.size() == 3 && upper(tokens[1]) == "WHERE" &&
            parseCondition(tokens[2], command.whereKey, command.whereValue)) {
            command.type = CommandType::DeleteWhere;
            return command;
        }

        command.error = "Use DELETE WHERE field=value.";
        return command;
    }

    command.error = "Unknown command. Type HELP to see the commands.";
    return command;
}

void printHelp() {
    std::cout << "Available commands:\n"
              << "  INSERT key=value ...                      (add a record)\n"
              << "  SELECT ALL                                (show all records)\n"
              << "  SELECT WHERE field=value                  (show matching records)\n"
              << "  UPDATE WHERE field=value SET field=value  (change matching records)\n"
              << "  DELETE WHERE field=value                  (remove matching records)\n"
              << "  HELP                                      (show this command list)\n"
              << "  QUIT                                      (save and exit)\n"
              << "\nExample--TO INSERT A RECORD: INSERT name=Asha age=21\n"
              << "Use double quotes for values with spaces, such as name=\"Asha Bello\".\n";
}

void printRecords(const std::vector<Record>& records,
                  const std::string& emptyMessage = "No records yet.") {
    if (records.empty()) {
        std::cout << emptyMessage << '\n';
        return;
    }

    std::set<std::string> columnSet;

    for (const Record& record : records) {
        for (const auto& field : record) {
            columnSet.insert(field.first);
        }
    }

    const std::vector<std::string> columns(columnSet.begin(), columnSet.end());
    std::vector<std::size_t> widths;

    for (const std::string& column : columns) {
        std::size_t width = column.size();

        for (const Record& record : records) {
            auto field = record.find(column);
            const std::size_t valueWidth =
                field == record.end() ? 1 : field->second.size();
            width = std::max(width, valueWidth);
        }

        widths.push_back(width);
    }

    for (std::size_t i = 0; i < columns.size(); ++i) {
        std::cout << "| " << std::left
                  << std::setw(static_cast<int>(widths[i]))
                  << columns[i] << ' ';
    }
    std::cout << "|\n";

    for (std::size_t i = 0; i < columns.size(); ++i) {
        std::cout << "+-" << std::string(widths[i], '-') << '-';
    }
    std::cout << "+\n";

    for (const Record& record : records) {
        for (std::size_t i = 0; i < columns.size(); ++i) {
            auto field = record.find(columns[i]);
            const std::string value =
                field == record.end() ? "-" : field->second;

            std::cout << "| " << std::left
                      << std::setw(static_cast<int>(widths[i]))
                      << value << ' ';
        }
        std::cout << "|\n";
    }
}

std::string escapeField(const std::string& value) {
    std::string escaped;

    for (char ch : value) {
        if (ch == '\\') {
            escaped += "\\\\";
        } else if (ch == ';') {
            escaped += "\\;";
        } else if (ch == '=') {
            escaped += "\\=";
        } else if (ch == '\n') {
            escaped += "\\n";
        } else if (ch == '\r') {
            escaped += "\\r";
        } else {
            escaped += ch;
        }
    }

    return escaped;
}

std::string unescapeField(const std::string& value) {
    std::string unescaped;

    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            ++i;

            if (value[i] == 'n') {
                unescaped += '\n';
            } else if (value[i] == 'r') {
                unescaped += '\r';
            } else {
                unescaped += value[i];
            }
        } else {
            unescaped += value[i];
        }
    }

    return unescaped;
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

    if (escaped) {
        field += '\\';
    }

    fields.push_back(field);
    return fields;
}

std::size_t findSavedEquals(const std::string& field) {
    bool escaped = false;

    for (std::size_t i = 0; i < field.size(); ++i) {
        if (escaped) {
            escaped = false;
        } else if (field[i] == '\\') {
            escaped = true;
        } else if (field[i] == '=') {
            return i;
        }
    }

    return std::string::npos;
}

bool saveTable(const std::string& path, const std::vector<Record>& table) {
    std::ofstream output(path.c_str());

    if (!output) {
        return false;
    }

    for (const Record& record : table) {
        bool firstField = true;

        for (const auto& field : record) {
            if (!firstField) {
                output << ';';
            }

            output << escapeField(field.first) << '='
                   << escapeField(field.second);
            firstField = false;
        }

        output << '\n';
    }

    return static_cast<bool>(output);
}

std::size_t loadTable(const std::string& path, std::vector<Record>& table) {
    std::ifstream input(path.c_str());

    if (!input) {
        return 0;
    }

    std::string line;

    while (std::getline(input, line)) {
        if (line.empty()) {
            continue;
        }

        Record record;
        bool valid = true;
        const std::vector<std::string> fields = splitSavedFields(line);

        for (const std::string& savedField : fields) {
            const std::size_t equals = findSavedEquals(savedField);

            if (equals == std::string::npos) {
                valid = false;
                break;
            }

            const std::string key =
                unescapeField(savedField.substr(0, equals));
            const std::string value =
                unescapeField(savedField.substr(equals + 1));

            if (key.empty() || record.find(key) != record.end()) {
                valid = false;
                break;
            }

            record[key] = value;
        }

        if (valid && !record.empty()) {
            table.push_back(record);
        }
    }

    return table.size();
}

bool matches(const Record& record, const std::string& key,
             const std::string& value) {
    auto field = record.find(key);
    return field != record.end() && field->second == value;
}

int main() {
    const std::string savePath = "datavault.txt";
    std::vector<Record> table;
    const std::size_t loadedCount = loadTable(savePath, table);
    std::string line;

    std::cout << "------DATAVAULT IN-MEMORY TABLE------\n Type HELP for commands.\n"
              << "Loaded " << loadedCount << " record(s) from "
              << savePath << ".\n";

    while (true) {
        std::cout << "> ";

        if (!std::getline(std::cin, line)) {
            std::cout << '\n';

            if (saveTable(savePath, table)) {
                std::cout << "Data saved. Goodbye.\n";
            } else {
                std::cout << "Error: could not save data. Goodbye.\n";
            }

            break;
        }

        Command command = parseCommand(line);

        if (command.type == CommandType::Invalid) {
            if (!command.error.empty()) {
                std::cout << "Error: " << command.error << '\n';
            }
            continue;
        }

        if (command.type == CommandType::Help) {
            printHelp();
        } else if (command.type == CommandType::Quit) {
            if (saveTable(savePath, table)) {
                std::cout << "Data saved. Goodbye.\n";
            } else {
                std::cout << "Error: could not save data. Goodbye.\n";
            }
            break;
        } else if (command.type == CommandType::Insert) {
            table.push_back(command.fields);
            std::cout << "RECORD INSERTED!\n Enter a new command----(Input HELP for command list)\n";
        } else if (command.type == CommandType::SelectAll) {
            printRecords(table);
            std::cout << "Enter a new command----(Input HELP for command list)\n";
        } else if (command.type == CommandType::SelectWhere) {
            std::vector<Record> results;

            for (const Record& record : table) {
                if (matches(record, command.whereKey, command.whereValue)) {
                    results.push_back(record);
                }
            }

            printRecords(results, "No matching records.");
            std::cout << "Enter a new command----(Input HELP for command list)\n";
        } else if (command.type == CommandType::UpdateWhere) {
            std::size_t updatedCount = 0;

            for (Record& record : table) {
                if (matches(record, command.whereKey, command.whereValue)) {
                    record[command.updateKey] = command.updateValue;
                    ++updatedCount;
                }
            }

            std::cout << updatedCount
                      << " record(s) updated.\nEnter a new command----(Input HELP for command list)\n";
        } else if (command.type == CommandType::DeleteWhere) {
            std::vector<Record> remaining;
            std::size_t deletedCount = 0;

            for (const Record& record : table) {
                if (matches(record, command.whereKey, command.whereValue)) {
                    ++deletedCount;
                } else {
                    remaining.push_back(record);
                }
            }

            table.swap(remaining);
            std::cout << deletedCount
                      << " record(s) deleted.\nEnter a new command----(Input HELP for command list)\n";
        }
    }

    return 0;
}