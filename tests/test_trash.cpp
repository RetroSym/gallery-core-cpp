#include "check.h"
#include "../core/trash.h"
using namespace gl;

int main()
{
    CHECK_STR(pathName("E:\\Images\\201301\\201301A0\\21012013001.jpg"), "21012013001.jpg");
    CHECK_STR(pathName("a.jpg"), "a.jpg");
    CHECK_STR(pathName("E:\\"), "");

    Trash t;
    char s[64];
    t.storedName("E:\\Images\\a.jpg", s);
    CHECK_STR(s, "0_a.jpg");
    i64 day = 86400, now = 1700000000;
    CHECK(t.add("E:\\Images\\a.jpg", s, now, 31000000));
    t.storedName("E:\\Videos\\b.mp4", s);
    CHECK_STR(s, "1_b.mp4");
    CHECK(t.add("E:\\Videos\\b.mp4", s, now + day, 5000));
    CHECK_INT(t.count(), 2);
    CHECK_INT(t.find("1_b.mp4"), 1);
    CHECK_INT(t.find("nope"), -1);
    CHECK_INT((int)(t.totalSize() - 31005000), 0);

    // long names keep their extension
    t.storedName("E:\\x\\aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.jpeg", s);
    CHECK((int)strlen(s) <= 63);
    CHECK(strncmp(s, "2_", 2) == 0);
    CHECK(strcmp(s + strlen(s) - 5, ".jpeg") == 0);

    // days left and expiry
    CHECK_INT(t.daysLeft(0, now), 30);
    CHECK_INT(t.daysLeft(0, now + day / 2), 30);
    CHECK_INT(t.daysLeft(0, now + 29 * day + 1), 1);
    CHECK_INT(t.daysLeft(0, now + 30 * day), 0);
    Vec<int> ex;
    t.expired(now + 29 * day, ex);
    CHECK_INT(ex.size(), 0);
    t.expired(now + 30 * day, ex);
    CHECK_INT(ex.size(), 1);
    CHECK_INT(ex[0], 0);
    t.expired(now + 40 * day, ex);
    CHECK_INT(ex.size(), 2);

    // newest first
    Vec<int> ord;
    t.order(ord);
    CHECK_INT(ord.size(), 2);
    CHECK_INT(ord[0], 1);
    CHECK_INT(ord[1], 0);

    // save / load round trip
    Vec<u8> buf;
    int n = t.save(buf);
    CHECK(n > 20);
    Trash u;
    CHECK(u.load(buf.data(), n));
    CHECK_INT(u.count(), 2);
    CHECK_STR(u.at(0).original, "E:\\Images\\a.jpg");
    CHECK_STR(u.at(1).stored, "1_b.mp4");
    CHECK(u.at(1).deletedAt == now + day);
    CHECK((int)u.at(0).size == 31000000);
    // names after loading don't reuse numbers
    u.storedName("E:\\c.jpg", s);
    CHECK_STR(s, "2_c.jpg");

    // corrupt files load as empty
    buf.data()[20] ^= 1;
    CHECK(!u.load(buf.data(), n));
    CHECK_INT(u.count(), 0);
    CHECK(!u.load(buf.data(), 5));
    CHECK(!u.load(0, 0));

    // a stored name that tries to leave the trash folder is refused
    Trash bad;
    bad.add("E:\\a.jpg", "..\\..\\sys", now, 1);
    n = bad.save(buf);
    CHECK(!u.load(buf.data(), n));

    // remove
    t.remove(0);
    CHECK_INT(t.count(), 1);
    CHECK_STR(t.at(0).stored, "1_b.mp4");
    TEST_DONE("trash");
}
