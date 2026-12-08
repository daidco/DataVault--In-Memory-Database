# DataVault: Week 3 Indexing

DataVault uses a hash-based index to find records faster. The index maps each value in a field to the positions of records that contain that value. The `name` field is indexed when the program starts. Use `INDEX field` to build an index for another field while the program is running.

`SELECT WHERE` uses an index when one exists for the field; otherwise, it checks the records one by one. Indexes use extra memory, and the program keeps them up to date when records are inserted, updated, or deleted.

Use `BENCHMARK [record-count]` to generate temporary sample records and compare indexed lookups with linear scans. For example, `BENCHMARK 10000` compares both methods using 10,000 generated records and 1,000 lookups each. The sample records are not added to your saved table, and the timings vary by computer.

## Commands

- `INSERT name=Asha age=21` — add a record
- `SELECT ALL` — show all records
- `SELECT WHERE name=Asha` — show matching records
- `UPDATE WHERE name=Asha SET age=22` — update matching records
- `DELETE WHERE name=Asha` — delete matching records
- `INDEX age` — build an index for `age`
- `BENCHMARK` — compare lookup speeds (defaults to 100,000 generated records)
- `HELP` — show the command list
- `QUIT` — save and exit

Use double quotes for values containing spaces, such as `INSERT name="Asha Bello" age=21`.

## Build

With a C++11 or newer compiler:

```bash
g++ -std=c++11 -O2 datavault.cpp -o datavault