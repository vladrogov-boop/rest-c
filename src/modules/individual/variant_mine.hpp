#pragma once
// Вариант: расчет индивидуальных пенсионных коэффициентов (ИПК)
// Студент: Рогов В. Д., УИБО-11-25

#include <string>
#include <sstream>
#include <iomanip>
#include <regex>
#include "../../json.hpp"

namespace TaskVariant {

    // Константы задачи (значения на 2026 год)
    const double BASE_LIMIT = 2979000;   // предельная база для взносов, руб.
    const double TARIFF = 0.30;          // единый тариф страховых взносов
    const double PENSION_PART = 0.534;   // доля взносов на страховую пенсию
    const double MAX_IPK = 10;           // максимальный ИПК за один год
    const double IPK_PRICE = 156.76;     // стоимость одного ИПК, руб.
    const double FIXED_PAY = 9584.69;    // фиксированная выплата, руб.
    const double MIN_STAZH = 15;         // минимальный страховой стаж, лет
    const double MIN_IPK = 30;           // минимальный ИПК для пенсии

    // Входные данные
    struct Input {
        double salary;         // средняя месячная зарплата, руб.
        int    work_years;     // количество лет работы
        int    nonins_type;    // вид нестрахового периода (0 - нет)
        double nonins_years;   // длительность нестрахового периода, лет
        std::string error;     // ошибка разбора JSON
    };

    // Выходные данные
    struct Output {
        double ipk_year;       // ИПК за один год работы
        double ipk_work;       // ИПК за все годы работы
        double ipk_nonins;     // ИПК за нестраховой период
        double ipk_total;      // суммарный ИПК
        double stazh;          // страховой стаж, лет
        bool   has_right;      // хватает ли стажа и ИПК для пенсии
        double pension;        // размер страховой пенсии, руб.
    };

    // Убрать пробелы и переносы строк по краям
    inline std::string trim(const std::string& s) {
        size_t a = s.find_first_not_of(" \t\r\n");
        size_t b = s.find_last_not_of(" \t\r\n");
        if (a == std::string::npos) return "";
        return s.substr(a, b - a + 1);
    }

    // Проверить, что строка - это число в формате JSON
    inline bool is_number(const std::string& s) {
        if (s.size() > 20) return false;
        std::regex r("-?(0|[1-9][0-9]*)(\\.[0-9]+)?");
        return std::regex_match(s, r);
    }

    // Разбор тела запроса: {"поле": число, "поле": число, ...}
    inline Input parse(const std::string& body) {
        Input in{};
        std::string s = trim(body);
        if (s.size() < 2 || s[0] != '{' || s[s.size() - 1] != '}') {
            in.error = "body must be a JSON object";
            return in;
        }
        s = trim(s.substr(1, s.size() - 2));
        if (!s.empty() && s[s.size() - 1] == ',') {
            in.error = "wrong JSON: extra comma";
            return in;
        }

        double work = 0, type = 0;
        bool f1 = false, f2 = false, f3 = false, f4 = false;
        std::stringstream ss(s);
        std::string part;
        while (std::getline(ss, part, ',')) {
            size_t p = part.find(':');
            if (p == std::string::npos) {
                in.error = "wrong JSON: ':' not found";
                return in;
            }
            std::string key = trim(part.substr(0, p));
            std::string val = trim(part.substr(p + 1));
            if (!is_number(val)) {
                in.error = "all values must be numbers";
                return in;
            }
            double x = std::stod(val);
            if (key == "\"salary\"")            { in.salary = x;       f1 = true; }
            else if (key == "\"work_years\"")   { work = x;            f2 = true; }
            else if (key == "\"nonins_type\"")  { type = x;            f3 = true; }
            else if (key == "\"nonins_years\"") { in.nonins_years = x; f4 = true; }
            else {
                in.error = "unknown field in JSON";
                return in;
            }
        }

        if (!f1)      in.error = "salary is required";
        else if (!f2) in.error = "work_years is required";
        else if (!f3) in.error = "nonins_type is required";
        else if (!f4) in.error = "nonins_years is required";
        else if (work < 1 || work > 60)
            in.error = "work_years must be in [1, 60]";
        else if (type < 0 || type > 5)
            in.error = "nonins_type must be in [0, 5]";
        else if (work != (int)work)
            in.error = "work_years must be integer";
        else if (type != (int)type)
            in.error = "nonins_type must be integer";
        else {
            in.work_years = (int)work;
            in.nonins_type = (int)type;
        }
        return in;
    }

    // Проверка ограничений. Возвращает "" если ошибок нет
    inline std::string validate(const Input& in) {
        if (!in.error.empty())
            return in.error;
        if (in.salary <= 0)
            return "salary must be > 0";
        if (in.work_years < 1 || in.work_years > 60)
            return "work_years must be in [1, 60]";
        if (in.nonins_type < 0 || in.nonins_type > 5)
            return "nonins_type must be in [0, 5]";
        if (in.nonins_years < 0 || in.nonins_years > 60)
            return "nonins_years must be in [0, 60]";
        if (in.nonins_type == 0 && in.nonins_years != 0)
            return "nonins_years must be 0 when nonins_type = 0";
        if (in.nonins_type != 0 && in.nonins_years == 0)
            return "nonins_years must be > 0 when nonins_type > 0";
        if ((in.nonins_type == 2 || in.nonins_type == 3) && in.nonins_years > 1.5)
            return "nonins_years must be <= 1.5 for one child";
        return "";
    }

    // Коэффициент за один год нестрахового периода
    inline double nonins_coef(int type) {
        double k;
        switch (type) {
        case 1:
            k = 1.8;   // военная служба по призыву
            break;
        case 2:
            k = 1.8;   // уход за первым ребенком до 1,5 лет
            break;
        case 3:
            k = 3.6;   // уход за вторым ребенком до 1,5 лет
            break;
        case 4:
            k = 5.4;   // уход за третьим и следующими детьми до 1,5 лет
            break;
        case 5:
            k = 1.8;   // уход за инвалидом I группы, ребенком-инвалидом, 80+
            break;
        default:
            k = 0;     // нестрахового периода нет
        }
        return k;
    }

    // Расчет ИПК и пенсии
    inline Output calculate(const Input& in) {
        Output out{};

        double year_salary = in.salary * 12;
        if (year_salary > BASE_LIMIT)
            year_salary = BASE_LIMIT;

        double sv = year_salary * TARIFF * PENSION_PART;    // взносы за год
        double nsv = BASE_LIMIT * TARIFF * PENSION_PART;    // нормативный размер

        out.ipk_year = sv / nsv * MAX_IPK;
        out.ipk_work = out.ipk_year * in.work_years;
        out.ipk_nonins = nonins_coef(in.nonins_type) * in.nonins_years;
        out.ipk_total = out.ipk_work + out.ipk_nonins;
        out.stazh = in.work_years + in.nonins_years;

        if (out.stazh >= MIN_STAZH && out.ipk_total >= MIN_IPK) {
            out.has_right = true;
            out.pension = out.ipk_total * IPK_PRICE + FIXED_PAY;
        } else {
            out.has_right = false;
            out.pension = 0;
        }
        return out;
    }

    // Число в строку с заданным количеством знаков после точки
    inline std::string num_str(double x, int digits) {
        std::stringstream ss;
        ss << std::fixed << std::setprecision(digits) << x;
        return ss.str();
    }

    // Формирование JSON-ответа
    inline std::string to_json(const Output& out) {
        JObj o;
        o.raw("ipk_year", num_str(out.ipk_year, 3));
        o.raw("ipk_work", num_str(out.ipk_work, 3));
        o.raw("ipk_nonins", num_str(out.ipk_nonins, 3));
        o.raw("ipk_total", num_str(out.ipk_total, 3));
        o.raw("stazh", num_str(out.stazh, 2));
        o.raw("has_right", out.has_right ? "true" : "false");
        o.raw("pension", num_str(out.pension, 2));
        return o.str();
    }

} // namespace TaskVariant
