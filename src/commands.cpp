#include "commands.h" // подключает функции
#include "cat.h"
#include <filesystem> // работа с файлами
#include <fstream> // чтение и запись файлов
#include <iostream> // ввод и вывод
#include <thread> // для sleep
#include <chrono> // для времени и задержки
#include <cstdlib> // систменые функции и std::getenv
#include <clocale> // локаль и кодировка
#include <cerrno>
#include <cctype> // std::isalnum
#include <limits> // ограничение типов
#include <random> // для случайных цифр
#include <sstream> // работа со строками как с потоками 
#include <algorithm> // std::clamp

#ifdef _WIN32
#include <conio.h>   // функции консоли windows
#include <process.h> // _getpid() на Windows
#else
#include <termios.h> // Linux/Unix
#include <unistd.h>  // системные функции Linux/Unix (getpid)
#endif

using namespace std;

std::atomic<bool> g_interrupted{false};

extern "C" void sigint_handler(int) {
    g_interrupted = true;
}

// для подсветки
#ifdef _WIN32
void init_win_console() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE) return;

    DWORD dwMode = 0;
    if (!GetConsoleMode(hOut, &dwMode)) return;

    dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOut, dwMode);
}
#endif


// анимация трех точек
void wait_dots(const string &msg) {
    cout << msg;
    for (int i = 0; i < 3; i++) {
        cout << ".";
        cout.flush();
        this_thread::sleep_for(chrono::milliseconds(500));
    }
    cout << "\n";
}


// привествие 
void print_welcome() {

    cout << Color::pink << R"(
 /\_/\
( o.o )
 > ^ <

)" << Color::reset;

    cout << Color::command
         << "Cat-Shell v0.2.5"
         << Color::reset << "\n";

    cout << Color::pink
         << "Котик ждет твоей команды."
         << Color::reset << "\n\n";
}

// создать папку
void cmd_mkdir(const string& argument) {
    if (argument.empty()) { 
        cout << "Cat-Shell: котик не нашел название папки. Возможно ты ее не указал\n";
        return;
    }
    try {
        if (filesystem::create_directories(argument)) {
            cout << "Котик создал папку " << argument << endl;
        } else if (filesystem::is_directory(argument)) {
            cout << "Cat-Shell: твоя папка и так уже существует\n";
        } else {
            cout << "Cat-Shell: \"" << argument << "\" уже существует и не является папкой\n";
        }
    } catch (const filesystem::filesystem_error& e) {
        cout << "Котик обнаружил ошибку " << e.what() << endl;
    }
}

// удалить папку
void cmd_rmdir(const string& argument) {
    if (argument.empty()) {
        cout << "Cat-Shell: котик не нашел название папки. Возможно ты ее не указал\n";
        return;
    }

    // точно ли удалить папку
    cout << "Котик собирается удалить папку \"" << argument << "\". Ты уверен? [y/N]: ";
    cout.flush();

    // получение ответа
    string answer;
    getline(cin, answer);

    if (answer != "y" && answer != "Y") {
        cout << "Котик передумал удалять папку" << endl;
        return;
    }

    error_code ec;
    if (!filesystem::exists(argument, ec)) {
        cout << "Cat-Shell: пока ты думал, котик заметил, что такой папки и так не существует\n";
        return;
    }

    if (!filesystem::is_directory(argument, ec)) {
        cout << "Cat-Shell: \"" << argument << "\" — не папка. Используй rm\n";
        return;
    }

    try {
        if (filesystem::remove(argument)) {
            cout << "Котик удалил папку " << argument << endl;
        } else {
            cout << "Cat-Shell: котик не смог удалить папку \"" << argument << "\"\n";
        }
    } catch (const filesystem::filesystem_error& e) {
        cout << "Котик обнаружил ошибку (возможно, папка не пуста): " << e.what() << endl;
    }
}

// удаление файла
void cmd_rm(const string& argument) {
    if (argument.empty()) {
        cout << "Cat-Shell: котик не нашел название файла. Возможно ты его не указал\n";
        return;
    }

    cout << "Котик собирается удалить файл \"" << argument << "\". Ты уверен? [y/N]: ";
    cout.flush();

    string answer;
    getline(cin, answer);

    if (answer != "y" && answer != "Y") {
        cout << "Котик передумал удалять файл" << endl;
        return;
    }

    error_code ec;
    if (!filesystem::exists(argument, ec)) {
        cout << "Cat-Shell: пока ты думал, котик заметил, что такого файла и так не существует\n";
        return;
    }

    if (filesystem::is_directory(argument, ec)) {
        cout << "Cat-Shell: \"" << argument << "\" — это папка. Используй rmdir\n";
        return;
    }

    try {
        if (filesystem::remove(argument)) {
            cout << "Котик удалил файл " << argument << endl;
        } else {
            cout << "Cat-Shell: котик не смог удалить файл \"" << argument << "\"\n";
        }
    } catch (const filesystem::filesystem_error& e) {
        cout << "Котик обнаружил ошибку: " << e.what() << endl;
    }
}

// домашняя директория пользователя для `cd` без аргумента
static filesystem::path get_home_dir() {
#ifdef _WIN32
    const char* userprofile = getenv("USERPROFILE");
    if (userprofile && *userprofile) return userprofile;

    const char* drive = getenv("HOMEDRIVE");
    const char* path = getenv("HOMEPATH");
    if (drive && path && *drive && *path) return string(drive) + string(path);
#else
    const char* home = getenv("HOME");
    if (home && *home) return home;
#endif
    return {};
}

// указать путь и перейти; без аргумента — в домашнюю папку
void cmd_cd(const string& argument) {
    filesystem::path target;

    if (argument.empty() || argument == "~") {
        target = get_home_dir();
        if (target.empty()) {
            cout << "Cat-Shell: котик не смог найти домашнюю папку\n";
            return;
        }
    } else if (argument.rfind("~/", 0) == 0 || argument.rfind("~\\", 0) == 0) {
        filesystem::path home = get_home_dir();
        if (home.empty()) {
            cout << "Cat-Shell: котик не смог найти домашнюю папку\n";
            return;
        }
        target = home / argument.substr(2);
    } else {
        target = argument;
    }

    try {
        filesystem::current_path(target);
    } catch (const filesystem::filesystem_error& e) {
        cout << "Котик обнаружил ошибку: " << e.what() << endl;
    }
}

// наша функция, не связанная с ориг терминалом
// выводит эмоцию котика в зависимости от аргумента
void cmd_pet(const string& argument) {
    if (argument == "sleep") {
        cout << R"(
 /\_/\
( -.- )
 > ^ <
)" << "\n";
    } else if (argument == "happy") {
        cout << R"(
 /\_/\
( ^.^ )
 > ^ <
)" << "\n";
    } else if (argument == "fright") {
        cout << R"(
 /\_/\
( O.O )
 > ^ <
)" << "\n";
    } else if (argument.empty()) {
        cout << R"(
 /\_/\
( o.o )
 > ^ <
)" << "\n";
    } else {
        cout << "Cat-Shell: котик не знает такую эмоцию\n";
        cout << "Доступно: sleep, happy, fright\n";
    }
}

// Cat-Shell команда
// управление котиком
void cmd_kitty(const string& argument) {

    // обновляем состояние перед каждым действием
    update_cat();

    // kitty и kitty status показывают состояние котика
    if (argument.empty() || argument == "status") {

        cout << R"(
 /\_/\
( o.o )
 > ^ <
)" << "\n";

        print_cat_status();

        return;
    }

    // покормить котика
    if (argument == "feed") {

        cat.satiety += 25;
        cat.happiness += 5;

        if (cat.satiety > 100)
            cat.satiety = 100;

        if (cat.happiness > 100)
            cat.happiness = 100;

        cout << R"(
 /\_/\
( ^.^ )
 > ^ <
)" << "\n";

        cout << "Котик поел. Мррр...\n";
        print_cat_status();

        // сохраняем новое состояние котика
        save_cat_state();

        return;
    }

    // поиграть с котиком
    else if (argument == "play") {

        // для игры нужна хотя бы немного энергии
        if (cat.energy < 20) {

            cout << "Котик слишком устал для игры.\n";
            cout << "Пусть поспит: kitty sleep\n";

            return;
        }

        // совсем голодный котик тоже не будет играть
        if (cat.satiety < 10) {

            cout << "Котик слишком голодный для игры.\n";
            cout << "Сначала покорми его: kitty feed\n";

            return;
        }

        cat.happiness += 20;
        cat.energy -= 20;
        cat.satiety -= 10;

        if (cat.happiness > 100)
            cat.happiness = 100;

        if (cat.satiety < 0)
            cat.satiety = 0;

        cout << R"(
 /\_/\
( >.< )
 > ^ <
)" << "\n";

        cout << "Котик играет! Мяу!\n";
        print_cat_status();

        // тгра изменила счастье, энергию и сытость. Сохраняем
        save_cat_state();

        return;
    }

    // уложить котика спать
    else if (argument == "sleep") {

        cat.energy += 40;
        cat.satiety -= 5;

        if (cat.energy > 100)
            cat.energy = 100;

        if (cat.satiety < 0)
            cat.satiety = 0;

        cout << R"(
 /\_/\
( -.- )
 > ^ <
)" << "\n";

        cout << "Котик уснул... Zzz...\n";
        print_cat_status();

        // сон восстановил энергию и потратил сытость. Сохраняем
        save_cat_state();

        return;
    }

    // погладить котика
    else if (argument == "pet") {

        cat.happiness += 10;

        if (cat.happiness > 100)
            cat.happiness = 100;

        cout << R"(
 /\_/\
( ^.^ )
 > ^ <
)" << "\n";

        cout << "Котик довольно мурчит.\n";
        print_cat_status();

         // поглаживание повысило счастье. Сохраняем
        save_cat_state();

        return;
    }

    // неизвестное действие
    else {

        cout << "Cat-Shell: котик не знает такого действия\n";
        cout << "Доступно: feed, play, sleep, pet, status\n";
    }
}

// показывает какие есть файлы
void cmd_ls() {
    wait_dots("Котенок перебирает файлы");
    try {
        vector<string> names;
        for (const auto &entry : filesystem::directory_iterator(filesystem::current_path())) {
            names.push_back(entry.path().filename().string());
        }

        sort(names.begin(), names.end());

        for (const auto &name : names) {
            cout << name << "\n";
        }
    } catch (const filesystem::filesystem_error &e) {
        cout << "Ошибка: " << e.what() << "\n";
    }
}

// показать путь
void cmd_pwd() {
    cout << filesystem::current_path().string() << "\n";
}

// очистить все
void cmd_clear() {
    wait_dots("Котик уже бежит все слизывать");
#ifdef _WIN32
    if (std::system("cls") == -1) {
        std::cerr << "cat_shell: failed to clear screen\n";
    }
#else
    if (std::system("clear") == -1) {
        std::cerr << "cat_shell: failed to clear screen\n";
    }
#endif
    print_welcome();
}

// показывает историю команд
void cmd_history(const vector<string>& history) {
    if (history.empty()) {
        cout << "Котик пока ничего не запомнил" << endl;
        return;
    }
    for (size_t i = 0; i < history.size(); i++) {
        cout << (i + 1) << ". " << history[i] << endl;
    }
}

// наша функция
// просто мяуканье
void cmd_meow() {
    // создание рандом числа
    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<> dist(1, 5);

    // засовываем число в переменную для различных манипуляций (ну в нашем случае просто if/else)
    int number = dist(gen);

    if (number == 1) cout << "Мррр...\n";
    else if (number == 2) cout << "Мур-мяу!\n";
    else if (number == 3) cout << "Мяааау...\n";
    else if (number == 4) cout << "Мяу!\n";
    else cout << "мр~\n";
}

// Функция-раскрывать для ВСЕХ переменных окружения
string expand_all_variables(string input) {
    // 1. Сначала железно чиним $$ (PID шелла)
    size_t pid_pos = 0;
    while ((pid_pos = input.find("$$", pid_pos)) != string::npos) {
        #ifdef _WIN32
            string pid_str = to_string(_getpid());
        #else
            string pid_str = to_string(getpid());
        #endif
        input.replace(pid_pos, 2, pid_str);
        pid_pos += pid_str.length();
    }

    // 2. Ищем любые другие переменные ($USER, $PATH, $HOME и т.д.)
    size_t i = 0;
    while ((i = input.find('$', i)) != string::npos) {
        // Проверяем, что это не одиночный $ на конце строки
        if (i + 1 >= input.length()) {
            i++;
            continue;
        }

        // Если встретили второй $, который не обработался (мало ли), пропускаем
        if (input[i + 1] == '$') {
            i += 2;
            continue;
        }

        // имя переменной не может начинаться с цифры
        size_t start = i + 1;
        if (start >= input.length()) {
            i++;
            continue;
        }
        const unsigned char first = static_cast<unsigned char>(input[start]);
        if (!std::isalpha(first) && input[start] != '_') {
            i++;
            continue;
        }

        // Выделяем имя переменной (идем вперед, пока идут буквы, цифры или подчеркивание)
        size_t len = 0;
        while (start + len < input.length() &&
               (std::isalnum(static_cast<unsigned char>(input[start + len])) || input[start + len] == '_')) {
            len++;
        }

        if (len > 0) {
            string var_name = input.substr(start, len);

            // Запрашиваем переменную у Linux
            const char* env_val = getenv(var_name.c_str());
            string replacement = (env_val != nullptr) ? string(env_val) : "";

            // Подменяем $VAR на реальное значение в строке
            input.replace(i, len + 1, replacement);

            // Сдвигаем индекс на длину вставленного значения, чтобы продолжить поиск
            i += replacement.length();
        } else {
            // Если после $ идет символ, не являющийся именем (например, пробел), просто идем дальше
            i++;
        }
    }
    return input;
}

// и так понятно, тута просто выводит то, что написал в аргумент пользователь
void cmd_echo(const string& argument) {
    bool trailing_newline = true;
    string value = argument;

    // поддерживаем классический флаг -n: не печатать перевод строки
    if (value == "-n") {
        value.clear();
        trailing_newline = false;
    } else if (value.rfind("-n ", 0) == 0) {
        value.erase(0, 3);
        trailing_newline = false;
    }

    // Пропускаем весь аргумент через глобальный кошачий раскрыватель переменных
    string ready_output = expand_all_variables(value);
    cout << ready_output;
    if (trailing_newline) {
        cout << "\n";
    }
}

// выводит содержимое файла
void cmd_cat(const string& argument) {
    if (argument.empty()) {
        cout << "Cat-Shell: котик не нашел название файла. Возможно ты его не указал\n";
        return;
    }

    error_code ec;
    if (!filesystem::exists(argument, ec) || filesystem::is_directory(argument, ec) || ec) {
        cout << "Cat-Shell: котик не смог открыть файл \"" << argument << "\"\n";
        return;
    }

    ifstream file(argument);
    if (!file.is_open()) {
        cout << "Cat-Shell: котик не смог открыть файл \"" << argument << "\"\n";
        return;
    }

    // вот тут и выводит
    string line;
    while (getline(file, line)) {
        cout << line << "\n";
    }
    file.close();

    if (file.bad()) {
        cout << "Cat-Shell: котик не смог дочитать файл \"" << argument << "\"\n";
    }
}

// ! Выводит текущую дату и время
void cmd_time() {
    wait_dots("Котик смотрит на настенные часы");

    // Получаем текущее системное время
    auto now = chrono::system_clock::now();
    auto in_time_t = chrono::system_clock::to_time_t(now);

    // Безопасно переводим в локальное время (работает и на Windows, и на Linux)
    tm buf;
#ifdef _WIN32
    localtime_s(&buf, &in_time_t);
#else
    localtime_r(&in_time_t, &buf);
#endif

    // Красиво выводим время
    cout << "Сейчас: " << put_time(&buf, "%Y-%m-%d %H:%M:%S") << "\n";
}

// и так ясно
void cmd_help(bool animated) {
    if (animated) {
        wait_dots("Котик торопится достать листок с подсказками");
    }
    cout << R"(
Доступные команды:
[Прочее]: 
  help            - показать эту справку
  version         - показать версию Cat-Shell
  history         - показать историю команд
  time            - показать текущую дату и время
  clear           - очистить экран
  exit            - выйти из оболочки

[Котик]:

  kitty           - показать состояние котика
  kitty status    - показать состояние котика
  kitty feed      - покормить котика
  kitty play      - поиграть с котиком
  kitty sleep     - уложить котика спать
  kitty pet       - погладить котика

  Котик постепенно теряет сытость, энергию и счастье.

Примеры:

  kitty
  kitty feed
  kitty play
  kitty sleep
  kitty pet

[Для работы]:  

  echo [text]     - вывести текст на экран
  cat [file]      - вывести содержимое файла
  pwd             - показать текущий путь
  ls              - список файлов и папок
  cd [path]       - поменять путь (без аргумента — в домашнюю папку)
  mkdir [name]    - создать папку
  rmdir [name]    - удалить пустую папку
  rm [file]       - удалить файл
  touch [file]    - создать пустой файл

[Команды Cat-Shell]: 
  meow            - мяукнуть
  pet [emotion] - показать котика с эмоцией
                  emotions: sleep, happy, fright

Примеры:
  ls
  kitty sleep
  rm notes.txt
  echo привет, котик
  cat readme.txt
)";
}

// версия проекта
void cmd_version() {
    cout << Color::command << "Cat-Shell v0.2.5" << Color::reset << "\n";
    cout << Color::pink << "Котик доволен своей версией" << Color::reset << "\n";
}

// создать файл
void cmd_touch(const string& argument) {
    if (argument.empty()) {
        cout << "Cat-Shell: котик не нашел название файла. Возможно ты его не указал\n";
        return;
    }

    error_code ec;
    if (filesystem::is_directory(argument, ec)) {
        cout << "Cat-Shell: \"" << argument << "\" — это папка, котик не станет создавать файл\n";
        return;
    }

    if (filesystem::exists(argument)) {
        error_code time_ec;
        filesystem::last_write_time(argument, filesystem::file_time_type::clock::now(), time_ec);
        if (time_ec) {
            cout << "Cat-Shell: котик не смог обновить время файла \"" << argument << "\"\n";
        } else {
            cout << "Котик обновил время файла " << argument << endl;
        }
        return;
    }

    ofstream file(argument);
    if (!file.is_open()) {
        cout << "Cat-Shell: котик не смог создать файл \"" << argument << "\"\n";
        return;
    }
    file.close(); 
    cout << "Котик создал файл " << argument << endl;
}

// свой ввод команты и аргумента с подсветкой синтаксиса
// я попросил ии сделать комментарии в этой функции
void redraw_input(
    const std::string& prompt,
    const std::string& input,
    std::size_t cursor
) {
    // Перерисовываем строку целиком
    cout << "\r\033[2K" << prompt;

    std::size_t space_pos = input.find(' ');

    // Если пробела нет — вся строка считается командой
    if (space_pos == std::string::npos) {
        cout << Color::command
             << input
             << Color::reset;
    } else {
        // До пробела красим как команду
        cout << Color::command
             << input.substr(0, space_pos)
             << Color::reset;

        cout << input.substr(space_pos, 1);

        // Всё после пробела — аргументы
        if (space_pos + 1 < input.size()) {
            cout << Color::argument
                 << input.substr(space_pos + 1)
                 << Color::reset;
        }
    }

    // Возвращаем курсор на нужную позицию
    if (cursor < input.size()) {
        cout << "\033[" << (input.size() - cursor) << "D";
    }

    cout.flush();
}

std::string read_input(
    const std::string& prompt,
    const std::vector<std::string>& history
) {
    std::string input;
    std::size_t cursor = 0;
    int ch;

    // индекс навигации по истории.
    // history.size() означает "мы не в истории" (текущий ввод)
    int history_index = static_cast<int>(history.size());

    // сохраняем текущий набранный текст, чтобы вернуть его,
    // когда пользователь спустится вниз за пределы истории
    std::string draft;

    // вспомогательная лямбда: подставляет строку из истории
    auto set_input = [&](const std::string& value) {
        input = value;
        cursor = input.size();
        redraw_input(prompt, input, cursor);
    };

#ifdef _WIN32

    while (true) {
        // Ctrl+C может прийти как сигнал и не попасть в _getch()
        if (g_interrupted) {
            g_interrupted = false;
            input.clear();
            cursor = 0;
            cout << "^C\n";
            return "";
        }

        ch = _getch();

        // Ctrl+C
        if (ch == 0x03) {
            input.clear();
            cursor = 0;
            cout << "^C\n";
            return "";
        }

        if (ch == EOF) {
            cout << '\n';
            break;
        }

        // Enter
        if (ch == '\r') {
            cout << '\n';
            break;
        }

        // Backspace
        if (ch == '\b') {
            if (cursor > 0) {
                input.erase(cursor - 1, 1);
                cursor--;
                redraw_input(prompt, input, cursor);
            }
            continue;
        }

        // Специальные клавиши Windows
        if (ch == 0 || ch == 224) {
            ch = _getch();

            // ↑ — вверх по истории
            if (ch == 72) {
                if (history_index == static_cast<int>(history.size())) {
                    // запоминаем то, что пользователь набрал до входа в историю
                    draft = input;
                }
                if (history_index > 0) {
                    history_index--;
                    set_input(history[history_index]);
                }
            }

            // ↓ — вниз по истории
            else if (ch == 80) {
                if (history_index < static_cast<int>(history.size())) {
                    history_index++;
                    if (history_index == static_cast<int>(history.size())) {
                        // вернулись к черновику
                        set_input(draft);
                    } else {
                        set_input(history[history_index]);
                    }
                }
            }

            // ←
            else if (ch == 75) {
                if (cursor > 0) {
                    cursor--;
                    cout << "\033[D";
                }
            }

            // →
            else if (ch == 77) {
                if (cursor < input.size()) {
                    cursor++;
                    cout << "\033[C";
                }
            }

            // Home
            else if (ch == 71) {
                if (cursor > 0) {
                    cout << "\033[" << cursor << "D";
                    cursor = 0;
                }
            }

            // End
            else if (ch == 79) {
                if (cursor < input.size()) {
                    cout << "\033[" << (input.size() - cursor) << "C";
                    cursor = input.size();
                }
            }

            // Delete
            else if (ch == 83) {
                if (cursor < input.size()) {
                    input.erase(cursor, 1);
                    redraw_input(prompt, input, cursor);
                }
            }

            continue;
        }

        // Обычный символ
        input.insert(cursor, 1, ch);
        cursor++;
        redraw_input(prompt, input, cursor);
    }

#else

    termios oldt{};
    termios newt{};

    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);

    auto read_byte = [](char& out) -> int {
        ssize_t n = read(STDIN_FILENO, &out, 1);
        if (n == 1) return 1;
        if (n == 0) return 0;
        return -1;
    };

    while (true) {
        char buf;
        int r = read_byte(buf);

        // Ctrl+C
        if (r == -1) {
            if (g_interrupted) {
                g_interrupted = false;
                input.clear();
                cursor = 0;
                cout << "^C\n";
                tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
                return "";
            }
            continue;
        }

        // EOF (Ctrl+D)
        if (r == 0) {
            cout << '\n';
            break;
        }

        ch = buf;

        // Enter
        if (ch == '\n') {
            cout << '\n';
            break;
        }

        // Backspace
        if (ch == 127) {
            if (cursor > 0) {
                input.erase(cursor - 1, 1);
                cursor--;
                redraw_input(prompt, input, cursor);
            }
            continue;
        }

        // Escape sequence
        if (ch == '\033') {
            char second;
            if (read_byte(second) != 1) break;

            if (second == '[') {
                char third;
                if (read_byte(third) != 1) break;

                // ↑ — вверх по истории
                if (third == 'A') {
                    if (history_index == static_cast<int>(history.size())) {
                        draft = input;
                    }
                    if (history_index > 0) {
                        history_index--;
                        set_input(history[history_index]);
                    }
                }

                // ↓ — вниз по истории
                else if (third == 'B') {
                    if (history_index < static_cast<int>(history.size())) {
                        history_index++;
                        if (history_index == static_cast<int>(history.size())) {
                            set_input(draft);
                        } else {
                            set_input(history[history_index]);
                        }
                    }
                }

                // ←
                else if (third == 'D') {
                    if (cursor > 0) {
                        cursor--;
                        cout << "\033[D";
                        cout.flush();
                    }
                }

                // →
                else if (third == 'C') {
                    if (cursor < input.size()) {
                        cursor++;
                        cout << "\033[C";
                        cout.flush();
                    }
                }

                // Home
                else if (third == 'H') {
                    if (cursor > 0) {
                        cout << "\033[" << cursor << "D";
                        cursor = 0;
                        cout.flush();
                    }
                }

                // End
                else if (third == 'F') {
                    if (cursor < input.size()) {
                        cout << "\033[" << (input.size() - cursor) << "C";
                        cursor = input.size();
                        cout.flush();
                    }
                }

                // Delete: ESC [ 3 ~
                else if (third == '3') {
                    char tilde;
                    read_byte(tilde);

                    if (cursor < input.size()) {
                        input.erase(cursor, 1);
                        redraw_input(prompt, input, cursor);
                    }
                }
            }

            continue;
        }

        // Обычный символ
        input.insert(cursor, 1, ch);
        cursor++;
        redraw_input(prompt, input, cursor);
    }

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);

#endif

    return input;
}

// проверяет, есть ли команда в PATH
bool command_exists(const string& cmd) {
    namespace fs = std::filesystem;

    // если путь абсолютный/относительный — просто проверим файл
    if (cmd.find('/') != string::npos
#ifdef _WIN32
        || cmd.find('\\') != string::npos
#endif
    ) {
        return fs::exists(cmd);
    }

    const char* path_env = getenv("PATH");
    if (!path_env) return false;

#ifdef _WIN32
    const char sep = ';';
    const vector<string> exts = {".exe", ".bat", ".cmd", ".com", ""};
#else
    const char sep = ':';
    const vector<string> exts = {""};
#endif

    string path_str = path_env;
    size_t start = 0, end;

    auto check_dir = [&](const string& dir) -> bool {
        for (const auto& ext : exts) {
            fs::path candidate = fs::path(dir) / (cmd + ext);
            if (fs::exists(candidate) && fs::is_regular_file(candidate)) {
#ifndef _WIN32
                auto perms = fs::status(candidate).permissions();
                if ((perms & fs::perms::owner_exec) == fs::perms::none &&
                    (perms & fs::perms::group_exec) == fs::perms::none &&
                    (perms & fs::perms::others_exec) == fs::perms::none)
                    continue;
#endif
                return true;
            }
        }
        return false;
    };

    while ((end = path_str.find(sep, start)) != string::npos) {
        if (check_dir(path_str.substr(start, end - start))) return true;
        start = end + 1;
    }
    return check_dir(path_str.substr(start));
}

// запускает внешнюю команду целиком (имя + аргументы)
void cmd_exec(const string& input) {
    if (input.empty()) return;

    int status = std::system(input.c_str());

    if (status == -1) {
        cout << "Cat-Shell: котик не смог запустить: " << input << "\n";
    }
}

// проверка команды
bool execute_command(const string &input, const vector<string>& history) {
    if (input.empty()) return true;

    string command;
    string argument;

    istringstream iss(input);
    iss >> command;

    getline(iss, argument);
    // убираем все ведущие пробелы/табы между командой и аргументом
    const auto first = argument.find_first_not_of(" \t");
    argument = (first == string::npos) ? "" : argument.substr(first);

    if (command == "exit") {

        // перед выходом сохраняем финальное состояние котика
        save_cat_state();

        cout << "Котик будет по тебе скучать(" << endl;
        return false;
    }

    if (command == "help") cmd_help();
    else if (command == "version") cmd_version();
    else if (command == "history") cmd_history(history);
    else if (command == "clear") cmd_clear();
    else if (command == "meow") cmd_meow();
    else if (command == "echo") cmd_echo(argument);
    else if (command == "cat") cmd_cat(argument);
    else if (command == "pwd") cmd_pwd();
    else if (command == "ls") cmd_ls();
    else if (command == "pet") cmd_pet(argument);
    else if (command == "kitty") cmd_kitty(argument);
    else if (command == "cd") cmd_cd(argument);
    else if (command == "mkdir") cmd_mkdir(argument);
    else if (command == "rmdir") cmd_rmdir(argument);
    else if (command == "rm") cmd_rm(argument);
    else if (command == "time") cmd_time();
    else if (command == "touch") cmd_touch(argument);
    else {
        // не встроенная — пробуем запустить как внешнюю
        if (command_exists(command)) {
            cmd_exec(input);
        } else {
            cout << "Cat-Shell: команда не найдена: " << command << "\n";
            cout << "Котик не нашел её" << endl;
        }
    }

    return true;
}

static string display_path() {
    string path = filesystem::current_path().string();
    string home = get_home_dir().string();

    if (!home.empty()) {
        while (home.size() > 1 && (home.back() == '/' || home.back() == '\\')) {
            home.pop_back();
        }

        if (path == home) {
            return "~";
        }

        if (path.size() > home.size() && path.compare(0, home.size(), home) == 0) {
            const char next = path[home.size()];
            if (next == '/' || next == '\\') {
                return "~" + path.substr(home.size());
            }
        }
    }

    return path;
}

// и так ясно)
string get_prompt() {
    return Color::pink + "🐱 Cat-Shell" + Color::reset + " "
        + Color::gray + display_path() + Color::reset
        + " " + Color::pink + "❯" + Color::reset + " ";
}
