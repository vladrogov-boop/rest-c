#pragma once
// 20 автотестов модуля расчета ИПК
// GET /api/v1.1/admin/run-tests-individual (только admin и owner)

#include <string>
#include <vector>
#include <cmath>
#include "task.hpp"

namespace IndividualTests {
    using namespace std;
    using namespace httplib;

    // Собрать тело запроса из четырех значений
    inline string make(string salary, string work, string type, string years) {
        return "{\"salary\":" + salary + ",\"work_years\":" + work +
               ",\"nonins_type\":" + type + ",\"nonins_years\":" + years + "}";
    }

    // Текст ошибки для тела запроса ("" если данные верные)
    inline string err(string body) {
        return TaskVariant::validate(TaskVariant::parse(body));
    }

    // Расчет по телу запроса
    inline TaskVariant::Output calc(string body) {
        return TaskVariant::calculate(TaskVariant::parse(body));
    }

    // Сравнение дробных чисел
    inline bool eq(double a, double b, double eps) {
        return fabs(a - b) < eps;
    }

    inline void init_routes(Server& svr) {
        svr.Get("/api/v1.1/admin/run-tests-individual",
                [](const Request& req, Response& res) {
            string role, name;
            if (!Auth::auth(req, role, name)) { res.status = 401; return; }
            if (!Auth::admin(role))           { res.status = 403; return; }

            string ok = make("100000", "30", "2", "1.5");   // контрольный пример

            vector<pair<string, bool>> tests = {
                // корректные данные
                {"OK: control example is valid",   err(ok) == ""},
                {"OK: ipk_year = 4.028",           eq(calc(ok).ipk_year, 4.028, 0.001)},
                {"OK: ipk_total = 123.546",        eq(calc(ok).ipk_total, 123.546, 0.001)},
                {"OK: pension = 28951.75",         eq(calc(ok).pension, 28951.75, 0.01)},
                {"OK: second child 1.5 y = 5.4",   eq(calc(make("100000","30","3","1.5")).ipk_nonins, 5.4, 0.001)},
                {"OK: third child 1.5 y = 8.1",    eq(calc(make("100000","30","4","1.5")).ipk_nonins, 8.1, 0.001)},
                // граничные значения
                {"EDGE: salary = limit, ipk = 10", eq(calc(make("248250","1","0","0")).ipk_year, 10, 0.001)},
                {"EDGE: salary > limit, ipk = 10", eq(calc(make("300000","1","0","0")).ipk_year, 10, 0.001)},
                {"EDGE: stazh 15 has right",       calc(make("100000","15","0","0")).has_right},
                {"EDGE: stazh 14 no right",        !calc(make("100000","14","0","0")).has_right},
                {"EDGE: ipk < 30 no right",        !calc(make("20000","20","0","0")).has_right},
                {"EDGE: work_years = 60 is valid", err(make("100000","60","0","0")) == ""},
                {"EDGE: work_years = 61 error",    err(make("100000","61","0","0")) != ""},
                // неверные данные
                {"BAD: salary = 0",                err(make("0","30","0","0")) != ""},
                {"BAD: salary is text",            err(make("\"abc\"","30","0","0")) != ""},
                {"BAD: nonins_type = 6",           err(make("100000","30","6","1")) != ""},
                {"BAD: child care 2 years",        err(make("100000","30","2","2")) != ""},
                {"BAD: work_years = 10.5",         err(make("100000","10.5","0","0")) != ""},
                // неполные данные
                {"PART: no salary",                err("{\"work_years\":30,\"nonins_type\":0,\"nonins_years\":0}") == "salary is required"},
                {"PART: empty body",               err("") != ""},
            };

            int passed = 0;
            JArr cases;
            for (size_t i = 0; i < tests.size(); i++) {
                if (tests[i].second) passed++;
                JObj o;
                o.int_("tc_id", i + 1);
                o.str("name", tests[i].first);
                o.str("status", tests[i].second ? "PASSED" : "FAILED");
                cases.add(o.str());
            }

            int total = tests.size();
            JObj rep;
            rep.str("status", passed == total ? "success" : "failed");
            rep.int_("total_tests", total);
            rep.int_("passed", passed);
            rep.int_("failed", total - passed);
            rep.raw("test_cases", cases.str());
            res.set_content(rep.str(), "application/json");
        });
    }
}
