#include <string.h>

#include "unit.h"
#include "../src/core/config.h"
#include "../src/core/proto.h"

TEST(test_parse_start) {
    cmd_t c;
    ASSERT(proto_parse_cmd("{\"c\":\"start\",\"ch\":\"A\"}", &c) == 0);
    ASSERT(c.type == CMD_START);
    ASSERT(c.ch == 0);
}

TEST(test_parse_set_rate_modes) {
    cmd_t c;
    ASSERT(proto_parse_cmd("{\"c\":\"set_rate\",\"ch\":\"B\",\"rate\":3.5,\"mode\":\"staged\"}", &c) == 0);
    ASSERT(c.type == CMD_SET_RATE);
    ASSERT(c.ch == 1);
    ASSERT_NEAR(c.value, 3.5, 1e-12);
    ASSERT(c.mode == 2);
    ASSERT(proto_parse_cmd("{\"c\":\"set_rate\",\"ch\":\"A\",\"rate\":1,\"mode\":\"preview\"}", &c) == 0);
    ASSERT(c.mode == 1);
    ASSERT(proto_parse_cmd("{\"c\":\"set_rate\",\"ch\":\"A\",\"rate\":1}", &c) == 0);
    ASSERT(c.mode == 0);
}

TEST(test_parse_other_commands) {
    cmd_t c;
    ASSERT(proto_parse_cmd("{\"c\":\"pause\",\"ch\":\"B\"}", &c) == 0 && c.type == CMD_PAUSE && c.ch == 1);
    ASSERT(proto_parse_cmd("{\"c\":\"resume\",\"ch\":\"A\"}", &c) == 0 && c.type == CMD_RESUME);
    ASSERT(proto_parse_cmd("{\"c\":\"stop_all\"}", &c) == 0 && c.type == CMD_STOP_ALL);
    ASSERT(proto_parse_cmd("{\"c\":\"syringe\",\"ch\":\"A\",\"ml\":10}", &c) == 0 && c.type == CMD_SYRINGE && (int)c.value == 10);
    ASSERT(proto_parse_cmd("{\"c\":\"occlude\",\"ch\":\"A\",\"on\":true}", &c) == 0 && c.type == CMD_OCCLUDE && c.flag == 1);
    ASSERT(proto_parse_cmd("{\"c\":\"occlude\",\"ch\":\"A\",\"on\":false}", &c) == 0 && c.flag == 0);
    ASSERT(proto_parse_cmd("{\"c\":\"speed\",\"x\":60}", &c) == 0 && c.type == CMD_SPEED && (int)c.value == 60);
    ASSERT(proto_parse_cmd("{\"c\":\"power\",\"mains\":false}", &c) == 0 && c.type == CMD_POWER && c.flag == 0);
    ASSERT(proto_parse_cmd("{\"c\":\"reboot\"}", &c) == 0 && c.type == CMD_REBOOT);
    ASSERT(proto_parse_cmd("{\"c\":\"trial_mode\",\"on\":true}", &c) == 0 && c.type == CMD_TRIAL && c.flag == 1);
    ASSERT(proto_parse_cmd("{\"c\":\"silence\",\"ms\":120000}", &c) == 0 && c.type == CMD_SILENCE && c.value == 120000);
    ASSERT(proto_parse_cmd("{\"c\":\"silence\",\"ms\":-1}", &c) == -1);
    ASSERT(proto_parse_cmd("{\"c\":\"sensor\",\"ch\":\"B\",\"ok\":false}", &c) == 0 && c.type == CMD_SENSOR && c.ch == 1 && c.flag == 0);
}

TEST(test_reject_malformed) {
    cmd_t c;
    ASSERT(proto_parse_cmd("not json", &c) == -1);
    ASSERT(proto_parse_cmd("{\"c\":\"launch_rocket\"}", &c) == -1);
    ASSERT(proto_parse_cmd("{\"c\":\"start\",\"ch\":\"Z\"}", &c) == -1);
    ASSERT(proto_parse_cmd("{\"c\":\"set_rate\",\"ch\":\"A\"}", &c) == -1);
    ASSERT(proto_parse_cmd("{\"c\":\"set_rate\",\"ch\":\"A\",\"rate\":-1}", &c) == -1);
    ASSERT(proto_parse_cmd("", &c) == -1);
}

TEST(test_telemetry_shape) {
    static guardian_t g;
    const syringe_t *s[2] = {syringe_by_ml(20), syringe_by_ml(10)};
    double fill[2] = {20.0, 10.0};
    line_geom_t geom = {{0.5, 0.5}, 1.0, {37.8, 37.8}};
    g_init(&g, s, fill, &geom);
    g.ch[0].last_p = 4.25f;
    char buf[1024];
    int n = proto_tel(&g, 1, 12345, buf, sizeof buf);
    ASSERT(n > 0);
    ASSERT(strstr(buf, "{\"t\":\"tel\",\"ts\":12345,\"sim\":true,\"ch\":[") == buf);
    ASSERT(strstr(buf, "\"id\":\"A\",\"state\":\"IDLE\"") != NULL);
    ASSERT(strstr(buf, "\"p\":4.25") != NULL);
    ASSERT(strstr(buf, "\"syringe\":10") != NULL);
    ASSERT(strstr(buf, "\"power\":\"MAINS\"") != NULL);
    ASSERT(strstr(buf, "\"expect\":4.25") != NULL); /* not learned yet: expect = measured */
    ASSERT(strstr(buf, "\"ml\":0.000") != NULL); /* ML probability, none scored yet */
    ASSERT(strstr(buf, "\"limit\":300") != NULL);
    ASSERT(buf[n - 1] == '}');
}

TEST(test_event_line) {
    g_event_t e = {1000, EV_ALARM, 0, AL_RESIDUAL, "RESIDUAL"};
    char buf[256];
    proto_event(&e, buf, sizeof buf);
    ASSERT(strcmp(buf, "{\"t\":\"evt\",\"ts\":1000,\"kind\":\"ALARM\",\"ch\":\"A\",\"alarms\":[\"RESIDUAL\"],\"detail\":\"RESIDUAL\"}") == 0);
}

int main(void) {
    RUN(test_parse_start);
    RUN(test_parse_set_rate_modes);
    RUN(test_parse_other_commands);
    RUN(test_reject_malformed);
    RUN(test_telemetry_shape);
    RUN(test_event_line);
    UNIT_END();
}
