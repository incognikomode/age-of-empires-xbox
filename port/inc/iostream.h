#pragma once
// The game only declares stream operators for its string classes; nothing it does at run time uses them.
class ostream { public: ostream& operator<<(const char*) { return *this; } ostream& operator<<(char) { return *this; } ostream& operator<<(int) { return *this; } ostream& operator<<(float) { return *this; } };
class istream { public: istream& operator>>(char*) { return *this; } istream& getline(char*, int, char = 10) { return *this; } istream& get(char*, int, char = 10) { return *this; } istream& get(char&) { return *this; } int eof() { return 1; } };
