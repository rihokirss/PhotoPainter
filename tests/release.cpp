#include "release.h"
#include "local_name.h"
#include <cassert>
#include <string>

int main() {
    using namespace release;
    assert(current() > 0);
    assert(untilCheck(100, 0) == 0 && untilCheck(100, 101) == 0);
    assert(untilCheck(100 + day - 1, 100) == 1 && !untilCheck(100 + day, 100));
    assert(!powered(false, -1) && !powered(false, 39) && powered(true, -1) && powered(false, 40));
    assert(validLocalName("raam") && validLocalName("tuba-2"));
    for (auto s : {"", ".local", "foo.local", "a b", "a-", "-a", "photopainter", "Ü",
                   "123456789012345678901234567890123"})
        assert(!validLocalName(s));
    Manifest m;
    const auto tail = " " + std::string(64, 'a') + "\n" + std::string(140, 'b');
    const auto valid = "PhotoPainter-S3/v1.12.3 2000000" + tail;
    assert(m.parse(valid.c_str()) && m.code == 1012003 && m.size == 2000000 && !strcmp(m.tag, "1.12.3"));
    for (auto s : {"Other/v1.0.0 300", "PhotoPainter-S3/v2.0.0-rc 300", "PhotoPainter-S3/v01.0.0 300",
                   "PhotoPainter-S3/v1.0.1 2555905", "PhotoPainter-S3/v1.0.1 1",
                   "PhotoPainter-S3/v9999999999.1.1 300"})
        assert(!m.parse((s + tail).c_str()));
    assert(!m.parse((valid + "q").c_str()));
}
