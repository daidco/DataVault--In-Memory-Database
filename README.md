DataVault: In-Memory Database
DataVault is a beginner-friendly C++ command-line program for adding, viewing, filtering, updating, and deleting records. Each record stores key-value pairs, such as name=Asha and age=21.

Records are saved to datavault.txt when you quit and loaded automatically the next time you run the program.

Build and run:
You need g++ and a C++11-compatible compiler. In PowerShell, go to the folder containing main.cpp and run:
g++ -std=c++11 -Wall -Wextra -pedantic main.cpp -o datavault.exe
.\datavault.exe

Commands:
Type a command at the > prompt and press Enter.
Command	What it does:
INSERT name=Asha age=21	Adds a record with the specified fields.
SELECT ALL	Displays all records in a table.
SELECT WHERE age=21	Displays records where the field matches the value.
UPDATE WHERE name=Asha SET age=22	Changes a field in each matching record.
DELETE WHERE name=Asha	Removes each matching record.
HELP	Displays the command list.
QUIT	Saves the records and exits.


Command words such as select, where, and set can be typed in uppercase or lowercase.
Entering values
Write each field as key=value, without spaces around =:
INSERT name=Asha age=21
Put double quotes around values that contain spaces:
INSERT name="Asha Bello" age=21
SELECT WHERE name="Asha Bello"
Each WHERE command uses one exact-match condition. For example, SELECT WHERE age=21 shows records whose age value is exactly 21.

After an operation, DataVault displays a message prompting you to enter another command. Type HELP to see the command list again.

Saving records:
DataVault reads and writes datavault.txt in the folder where you run the program. Each line stores one record, with fields separated by semicolons and written as key=value pairs. Special characters are escaped so they can be saved safely.

The program saves automatically when you enter QUIT. Keep datavault.txt if you want to preserve your records between runs.