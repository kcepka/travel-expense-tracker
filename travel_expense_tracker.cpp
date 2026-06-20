// =========================================================================
//  Трекер подорожніх витрат (Travel Expense Tracker)
//  Консольна утиліта на C++ для обліку витрат під час подорожей.
//
//  Можливості:
//    - Додавання витрат (країна, категорія, сума, валюта, дата, коментар)
//    - Збереження у файл та автоматичне завантаження при старті
//    - Перегляд усіх витрат
//    - Перегляд за країнами та категоріями
//    - Підсумки за країнами
//    - Загальна сума витрат
//    - Визначення найдорожчої категорії витрат
//    - Захист від некоректного введення (програма не завершується аварійно)
// =========================================================================

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <utility>
#include <algorithm>
#include <iomanip>
#include <cctype>

using namespace std;

// -------------------------------------------------------------------------
// Структура для зберігання однієї витрати
// -------------------------------------------------------------------------
struct Expense {
    string country;   // Країна
    string category;  // Категорія (Житло, Їжа, Транспорт, Розваги тощо)
    double amount;    // Сума
    string currency;  // Валюта (UAH, USD, EUR ...)
    string date;      // Дата (необов'язково)
    string comment;   // Коментар (необов'язково)
};

const string DEFAULT_FILENAME = "expenses.txt";

// -------------------------------------------------------------------------
// Допоміжні функції
// -------------------------------------------------------------------------

// Видаляє пробіли, табуляції та символи переходу рядка з початку і кінця рядка
string trim(const string &s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

// Прибирає символ-роздільник '|' із поля, щоб не зламати формат файлу
string sanitizeField(string s) {
    replace(s.begin(), s.end(), '|', ' ');
    return s;
}

// Зчитує непорожній рядок тексту, доки користувач не введе щось значуще
string readNonEmptyString(const string &prompt) {
    string line;
    while (true) {
        cout << prompt;
        if (!getline(cin, line)) {
            // Потік введення завершився або стався збій - відновлюємо його
            cin.clear();
            cout << "\nПомилка введення. Спробуйте ще раз.\n";
            continue;
        }
        line = trim(line);
        if (line.empty()) {
            cout << "Помилка: поле не може бути порожнім. Спробуйте ще раз.\n";
            continue;
        }
        return sanitizeField(line);
    }
}

// Зчитує необов'язковий рядок тексту (може бути порожнім)
string readOptionalString(const string &prompt) {
    string line;
    cout << prompt;
    if (!getline(cin, line)) {
        cin.clear();
        return "";
    }
    return sanitizeField(trim(line));
}

// Безпечно зчитує додатне дійсне число (підтримує і крапку, і кому)
double readPositiveDouble(const string &prompt) {
    string line;
    while (true) {
        cout << prompt;
        if (!getline(cin, line)) {
            cin.clear();
            cout << "\nПомилка введення. Спробуйте ще раз.\n";
            continue;
        }
        line = trim(line);
        for (auto &c : line) if (c == ',') c = '.';

        if (line.empty()) {
            cout << "Помилка: сума не може бути порожньою.\n";
            continue;
        }
        try {
            size_t pos;
            double value = stod(line, &pos);
            while (pos < line.size() && isspace((unsigned char)line[pos])) pos++;
            if (pos != line.size()) throw invalid_argument("зайві символи");
            if (value <= 0) {
                cout << "Помилка: сума має бути додатним числом, більшим за 0.\n";
                continue;
            }
            return value;
        } catch (...) {
            cout << "Помилка: введіть коректне число (наприклад: 123.45).\n";
        }
    }
}

// Безпечно зчитує номер пункту меню в заданому діапазоні
int readMenuChoice(int minV, int maxV) {
    string line;
    while (true) {
        cout << "\nВаш вибір: ";
        if (!getline(cin, line)) {
            cin.clear();
            cout << "\nПомилка введення. Спробуйте ще раз.\n";
            continue;
        }
        line = trim(line);
        try {
            size_t pos;
            int value = stoi(line, &pos);
            if (pos != line.size()) throw invalid_argument("не число");
            if (value < minV || value > maxV) {
                cout << "Будь ласка, введіть число від " << minV << " до " << maxV << ".\n";
                continue;
            }
            return value;
        } catch (...) {
            cout << "Помилка: введіть ціле число від " << minV << " до " << maxV << ".\n";
        }
    }
}

// -------------------------------------------------------------------------
// Робота з файлом
// -------------------------------------------------------------------------

void saveToFile(const vector<Expense> &expenses, const string &filename) {
    ofstream out(filename, ios::trunc);
    if (!out.is_open()) {
        cout << "Помилка: не вдалося відкрити файл \"" << filename << "\" для запису.\n";
        return;
    }
    for (const auto &e : expenses) {
        out << sanitizeField(e.country) << "|"
            << sanitizeField(e.category) << "|"
            << fixed << setprecision(2) << e.amount << "|"
            << sanitizeField(e.currency) << "|"
            << sanitizeField(e.date) << "|"
            << sanitizeField(e.comment) << "\n";
    }
    out.close();
    cout << "Дані успішно збережено у файл \"" << filename << "\".\n";
}

bool loadFromFile(vector<Expense> &expenses, const string &filename) {
    ifstream in(filename);
    if (!in.is_open()) {
        cout << "Файл \"" << filename << "\" не знайдено. Починаємо з порожнім списком витрат.\n";
        return false;
    }

    vector<Expense> loaded;
    string line;
    int skipped = 0;

    while (getline(in, line)) {
        if (trim(line).empty()) continue;

        // Розбиваємо рядок на поля за символом '|'
        vector<string> fields;
        stringstream ss(line);
        string field;
        while (getline(ss, field, '|')) fields.push_back(field);
        while (fields.size() < 6) fields.push_back(""); // доповнюємо відсутні кінцеві поля

        if (fields.size() < 3) { skipped++; continue; }

        Expense e;
        e.country  = trim(fields[0]);
        e.category = trim(fields[1]);

        try {
            e.amount = stod(trim(fields[2]));
        } catch (...) {
            skipped++;
            continue;
        }

        e.currency = trim(fields[3]);
        if (e.currency.empty()) e.currency = "UAH";
        e.date    = trim(fields[4]);
        e.comment = trim(fields[5]);

        if (e.country.empty() || e.category.empty() || e.amount <= 0) {
            skipped++;
            continue;
        }
        loaded.push_back(e);
    }
    in.close();

    expenses = loaded;
    cout << "Завантажено " << expenses.size() << " запис(ів) з файлу \"" << filename << "\".";
    if (skipped > 0) cout << " Пропущено " << skipped << " пошкоджений(і) рядок(ки).";
    cout << "\n";
    return true;
}

// -------------------------------------------------------------------------
// Логіка пунктів меню
// -------------------------------------------------------------------------

void addExpense(vector<Expense> &expenses, const string &filename) {
    cout << "\n--- Додавання нової витрати ---\n";
    Expense e;
    e.country  = readNonEmptyString("Країна: ");
    e.category = readNonEmptyString("Категорія витрати (напр. Житло, Їжа, Транспорт): ");
    e.amount   = readPositiveDouble("Сума витрати: ");

    string currency = readOptionalString("Валюта (напр. UAH, USD, EUR) [за замовчуванням UAH]: ");
    e.currency = currency.empty() ? "UAH" : currency;

    e.date    = readOptionalString("Дата (напр. 15.06.2026), можна залишити порожнім: ");
    e.comment = readOptionalString("Коментар (необов'язково): ");

    expenses.push_back(e);
    cout << "Витрату успішно додано.\n";
    saveToFile(expenses, filename); // автоматичне збереження після кожного додавання
}

void viewAll(const vector<Expense> &expenses) {
    if (expenses.empty()) {
        cout << "\nСписок витрат порожній.\n";
        return;
    }
    cout << "\n--- Усі витрати (" << expenses.size() << ") ---\n";
    int idx = 1;
    for (const auto &e : expenses) {
        cout << idx++ << ". " << e.country << " | " << e.category << " | "
             << fixed << setprecision(2) << e.amount << " " << e.currency;
        if (!e.date.empty())    cout << " | дата: " << e.date;
        if (!e.comment.empty()) cout << " | коментар: " << e.comment;
        cout << "\n";
    }
}

void viewByCountryAndCategory(const vector<Expense> &expenses) {
    if (expenses.empty()) {
        cout << "\nСписок витрат порожній.\n";
        return;
    }
    // країна -> категорія -> валюта -> сума
    map<string, map<string, map<string, double>>> data;
    for (const auto &e : expenses) data[e.country][e.category][e.currency] += e.amount;

    cout << "\n--- Витрати за країнами та категоріями ---\n";
    for (const auto &countryPair : data) {
        cout << "\nКраїна: " << countryPair.first << "\n";
        for (const auto &catPair : countryPair.second) {
            cout << "  Категорія: " << catPair.first << " -> ";
            bool first = true;
            for (const auto &curPair : catPair.second) {
                if (!first) cout << ", ";
                cout << fixed << setprecision(2) << curPair.second << " " << curPair.first;
                first = false;
            }
            cout << "\n";
        }
    }
}

void viewByCountry(const vector<Expense> &expenses) {
    if (expenses.empty()) {
        cout << "\nСписок витрат порожній.\n";
        return;
    }
    map<string, map<string, double>> totals; // країна -> валюта -> сума
    for (const auto &e : expenses) totals[e.country][e.currency] += e.amount;

    cout << "\n--- Підсумки за країнами ---\n";
    for (const auto &p : totals) {
        cout << p.first << ": ";
        bool first = true;
        for (const auto &cp : p.second) {
            if (!first) cout << ", ";
            cout << fixed << setprecision(2) << cp.second << " " << cp.first;
            first = false;
        }
        cout << "\n";
    }
}

void totalAmount(const vector<Expense> &expenses) {
    if (expenses.empty()) {
        cout << "\nСписок витрат порожній.\n";
        return;
    }
    map<string, double> sums; // валюта -> сума
    for (const auto &e : expenses) sums[e.currency] += e.amount;

    cout << "\n--- Загальна сума витрат ---\n";
    if (sums.size() == 1) {
        auto it = sums.begin();
        cout << "Загальна сума: " << fixed << setprecision(2) << it->second << " " << it->first << "\n";
    } else {
        cout << "Витрати зафіксовано у кількох валютах, автоматична конвертація не виконується.\n";
        cout << "Суми за кожною валютою:\n";
        for (const auto &p : sums)
            cout << "  " << p.first << ": " << fixed << setprecision(2) << p.second << "\n";
    }
}

void mostExpensiveCategory(const vector<Expense> &expenses) {
    if (expenses.empty()) {
        cout << "\nСписок витрат порожній.\n";
        return;
    }
    // (категорія, валюта) -> сума
    map<pair<string, string>, double> sums;
    for (const auto &e : expenses) sums[{e.category, e.currency}] += e.amount;

    string topCategory, topCurrency;
    double topAmount = -1;
    for (const auto &p : sums) {
        if (p.second > topAmount) {
            topAmount = p.second;
            topCategory = p.first.first;
            topCurrency = p.first.second;
        }
    }

    cout << "\n--- Найдорожча категорія ---\n";
    cout << "Категорія з найбільшими витратами: \"" << topCategory << "\" - "
         << fixed << setprecision(2) << topAmount << " " << topCurrency << "\n";

    cout << "\nУсі категорії за сумою витрат (від найбільшої до найменшої):\n";
    vector<pair<pair<string, string>, double>> vec(sums.begin(), sums.end());
    sort(vec.begin(), vec.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    for (const auto &p : vec) {
        cout << "  " << p.first.first << " (" << p.first.second << "): "
             << fixed << setprecision(2) << p.second << "\n";
    }
}

// -------------------------------------------------------------------------
// Меню
// -------------------------------------------------------------------------

void printMenu() {
    cout << "\n========== Трекер подорожніх витрат ==========\n";
    cout << "1. Додати витрату\n";
    cout << "2. Переглянути всі витрати\n";
    cout << "3. Перегляд за країнами та категоріями\n";
    cout << "4. Підсумки за країнами\n";
    cout << "5. Загальна сума витрат\n";
    cout << "6. Найдорожча категорія\n";
    cout << "7. Зберегти у файл\n";
    cout << "8. Завантажити з файлу\n";
    cout << "0. Вихід\n";
    cout << "================================================\n";
}

int main() {
    // Якщо на Windows кирилиця відображається некоректно, розкоментуйте рядок нижче:
    // setlocale(LC_ALL, "Ukrainian");

    string filename = DEFAULT_FILENAME;
    vector<Expense> expenses;

    cout << "Вітаємо у трекері подорожніх витрат!\n";
    loadFromFile(expenses, filename);

    while (true) {
        printMenu();
        int choice = readMenuChoice(0, 8);

        switch (choice) {
            case 1: addExpense(expenses, filename);        break;
            case 2: viewAll(expenses);                      break;
            case 3: viewByCountryAndCategory(expenses);     break;
            case 4: viewByCountry(expenses);                break;
            case 5: totalAmount(expenses);                  break;
            case 6: mostExpensiveCategory(expenses);        break;
            case 7: saveToFile(expenses, filename);         break;
            case 8: loadFromFile(expenses, filename);       break;
            case 0:
                cout << "До побачення! Гарної подорожі!\n";
                return 0;
        }
    }
}