"""Replay battery publication with the real PMIC snapshot and host IOKit stand-ins."""
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import unittest


POWER = Path(__file__).resolve().parents[1] / "package/Tb710fuPower"


class BatteryPublication(unittest.TestCase):
    def test_battery_data_snapshot(self):
        source = (POWER / "Tb710fuBattery.cpp").read_text(encoding="utf-8")
        codec = (POWER / "Tb710fuBattmgr.c").read_text(encoding="utf-8")
        snapshot = codec[codec.index("void tb710fu_battmgr_snapshot("):]
        publish = source.split("void publish() {", 1)[1].split("void counters()", 1)[0]
        helpers = source[source.index("    AppleSmartBatteryPack *pack ="):]
        helpers, reset = helpers.split("void resetBatteryLink() {", 1)
        reset = reset.split("tb710fu_battmgr_init(&bm);", 1)[0]
        # Exercise the capacity setters together, before adapter handling and updateStatus.
        start = publish.index("if (s.temperature_valid)")
        end = publish.index("OSDictionary *adapter", start)
        self.assertIn("setMaxCapacity(100);", publish[:start])
        self.assertIn("setCurrentCapacity((unsigned)s.percent);", publish[:start])
        self.assertLess(end, publish.index("updateStatus();"))
        replay = r"""
#include "Tb710fuBattmgr.h"
#include <cstdio>
#include <map>
#include <cassert>
#include <string>
@SNAPSHOT@
using Values = std::map<std::string, int>;
struct OSNumber {
    int value;
    static inline bool failOnce;
    static OSNumber *withNumber(unsigned long long n, int) {
        if (failOnce) { failOnce = false; return nullptr; }
        return new OSNumber{int(n)};
    }
    void release() { delete this; }
};
struct OSSymbol {
    const char *name;
    static const OSSymbol *withCString(const char *s) { return new OSSymbol{s}; }
    void release() const { delete this; }
};
#define OSSafeReleaseNULL(p) do { if (p) (p)->release(); (p) = nullptr; } while (0)
struct OSString {
    std::string value;
    static OSString *withCString(const char *s) { return new OSString{s}; }
    void release() { delete this; }
};
struct OSDictionary {
    Values fields;
    std::string label;
    static inline bool fail;
    static OSDictionary *withCapacity(unsigned) { return fail ? nullptr : new OSDictionary; }
    void setObject(const char *k, OSNumber *n) { fields[k] = n->value; }
    void setObject(const char *k, OSString *s) { assert(std::string(k) == "Serial"); label = s->value; }
    bool getObject(const std::string &k) { return k == "Serial" ? !label.empty() : fields.count(k); }
    void release() { delete this; }
};
constexpr int kIOServiceSynchronous = 1;
#define OSTypeAlloc(T) new T
struct Service {
    Values data, ids;
    void *parent = nullptr;
    unsigned registrations = 0;
    bool init() { return true; }
    bool setProperty(const char *k, uint64_t v, int bits) {
        assert(bits == 32); ids[k] = int(v); return true;
    }
    bool setProperty(const char *k, OSDictionary *d) {
        assert(std::string(k) == "BatteryData" && d->label == "TB710FU-BAT0");
        data = d->fields; return true;
    }
    void removeProperty(const char *) { data.clear(); }
    bool attach(void *p) { parent = p; return true; }
    void detach(void *p) { assert(parent == p); parent = nullptr; }
    void registerService(int) { assert(parent && !data.empty()); ++registrations; }
    void release() { delete this; }
};
struct AppleSmartBatteryPack : Service {};
struct AppleSmartBatteryBank : Service {};
struct Power {
    Tb710fuBattmgr bm{};
    Values data, staged, top;
    bool hasData = false;
    Power *properties = this;
    void removeObject(const std::string &k) { if (k == "BatteryData") { staged.clear(); hasData = false; } }
    void removeProperty(const std::string &k) { if (k == "BatteryData") data.clear(); }
    void number(const char *k, int v) { top[k] = v; }
    void setPSProperty(const OSSymbol *k, OSString *s) {
        assert(std::string(k->name) == "Serial" && s->value == "TB710FU-BAT0");
    }
    void setPSProperty(const OSSymbol *key, OSDictionary *dict) {
        if (std::string(key->name) == "BatteryData") { staged = dict->fields; hasData = true; }
    }
    @HELPERS@
    void loseLink() { @RESET@ }
    void publish() {
        Tb710fuBatterySnapshot s{};
        tb710fu_battmgr_snapshot(&bm, &s);
        @PUBLISH@
        if (hasData) data = staged;
    }
};
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed: %s\n", #x); return 1; } } while (0)
int main() {
    Power p;
    auto read = [&](unsigned field, int v) {
        p.bm.valid |= 1u << field;
        p.bm.value[field] = v;
    };
    read(BmDesign, 8860000); read(BmFull, 8860000); read(BmCycles, 106);
    read(BmCapacity, 7320); read(BmCharge, 6400123);
    p.publish();
    Values expected = {{"DesignCapacity", 8860}, {"FullChargeCapacity", 8860},
        {"MaxCapacity", 8860}, {"NominalChargeCapacity", 8860}, {"AppleRawMaxCapacity", 8860},
        {"RemainingCapacity", 6400}, {"AppleRawCurrentCapacity", 6400},
        {"StateOfCharge", 73}, {"CycleCount", 106}};
    CHECK(p.data == expected);
    CHECK(p.pack && p.bank && p.pack->parent == &p && p.bank->parent == p.pack);
    CHECK(p.pack->ids.at("BankCount") == 1 && !p.pack->ids.at("ID") && !p.bank->ids.at("ID"));
    CHECK(p.pack->data == expected && p.bank->data == expected);
    CHECK(p.top.at("AppleRawMaxCapacity") == 8860);
    OSNumber::failOnce = true;
    p.publish();
    CHECK(p.data.size() == 8 && !p.data.count("DesignCapacity"));
    CHECK(p.data.at("FullChargeCapacity") == 8860);
    read(BmFull, 8130000); read(BmCycles, 0); read(BmCharge, 0); read(BmCapacity, 0);
    p.publish();
    expected["FullChargeCapacity"] = expected["MaxCapacity"] = 8130;
    expected["NominalChargeCapacity"] = expected["AppleRawMaxCapacity"] = 8130;
    expected["RemainingCapacity"] = expected["AppleRawCurrentCapacity"] = 0;
    expected["StateOfCharge"] = expected["CycleCount"] = 0;
    CHECK(p.data == expected);
    read(BmCurrent, 340000); read(BmTemperature, 2789);
    p.publish();
    CHECK(p.data.at("AverageCurrent") == -340 && p.data.at("InstantAmperage") == -340);
    CHECK(p.data.at("Temperature") == 2789 && p.data.at("VirtualTemperature") == 2789);
    CHECK(p.pack->data == p.data && p.bank->data == p.data);
    p.bm.valid = 1u << BmDesign;
    p.publish();
    CHECK((p.data == Values{{"DesignCapacity", 8860}}));
    read(BmDesign, 0); read(BmFull, -1000); read(BmCharge, -1); read(BmCycles, -1);
    read(BmCapacity, -1);
    p.publish();
    CHECK(p.data.empty());
    read(BmCapacity, 9999);
    p.publish();
    CHECK((p.data == Values{{"StateOfCharge", 100}}));
    p.bm.valid = 0;
    p.publish();
    CHECK(p.data.empty());
    read(BmPresent, 1); read(BmFull, 8100000);
    p.publish();
    CHECK(p.data.at("FullChargeCapacity") == 8100);
    read(BmPresent, 0);
    p.publish();
    CHECK(p.data.empty() && p.pack->data.empty() && p.bank->data.empty());
    read(BmPresent, 1);
    p.publish();
    CHECK(!p.data.empty());
    OSDictionary::fail = true;
    p.publish();
    CHECK(p.data.empty() && p.staged.empty());
    OSDictionary::fail = false;
    p.publish();
    CHECK(p.data.at("MaxCapacity") == 8100);
    p.loseLink();
    CHECK(!p.hasData && p.data.empty() && p.staged.empty());
    CHECK(p.pack->data.empty() && p.bank->data.empty());
    CHECK(p.pack->registrations == 1 && p.bank->registrations == 1);
    p.pack->release(); p.bank->release(); p.packLabel->release();
}
""".replace("@SNAPSHOT@", snapshot).replace("@HELPERS@", helpers)
        replay = replay.replace("@PUBLISH@", publish[start:end]).replace("@RESET@", reset)
        with tempfile.TemporaryDirectory() as tmp:
            cpp = Path(tmp) / "battery.cpp"
            cpp.write_text(replay, encoding="utf-8")
            exe = cpp.with_suffix(".exe")
            cmd = shlex.split(os.getenv("CXX", "c++")) + shlex.split(os.getenv("CXXFLAGS", ""))
            subprocess.run([*cmd, "-std=c++17", "-I", str(POWER), str(cpp), "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True)
