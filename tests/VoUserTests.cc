// Unit tests for the option parser and the VO/role helpers (no XRootD needed).
#include <cstdio>
#include <string>

#include "VoUser.hh"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", \
                         __FILE__, __LINE__, #cond); ++failures; } } while (0)

int main()
{
    {   // full xroot line
        VoUser::Config c;
        CHECK(VoUser::Parse("vo=cms user=cms role=production:cmsprod,lcgadmin:cmsprod debug", c).empty());
        CHECK(c.vo == "cms" && c.user == "cms" && c.debug);
        CHECK(c.roles.size() == 2 && c.roles.at("production") == "cmsprod");
        CHECK(c.xtractor.empty() && c.rest.empty());
        CHECK(VoUser::UserFor(c, "production") == "cmsprod");
        CHECK(VoUser::UserFor(c, "NULL") == "cms");
        CHECK(VoUser::UserFor(c, nullptr) == "cms");
        CHECK(VoUser::Describe(c) == "VO cms -> cms, Role=lcgadmin -> cmsprod, Role=production -> cmsprod");
    }
    {   // http line: inner extractor parameters after " -- " are kept verbatim
        VoUser::Config c;
        CHECK(VoUser::Parse("vo=cms user=cms xtractor=libXrdVoms.so -- vos=cms|grpopt=usefirst", c).empty());
        CHECK(c.xtractor == "libXrdVoms.so");
        CHECK(c.rest == "vos=cms|grpopt=usefirst");
    }
    {   // trailing "--" with nothing after it
        VoUser::Config c;
        CHECK(VoUser::Parse("vo=cms user=cms xtractor=libXrdVoms.so --", c).empty());
        CHECK(c.rest.empty());
    }
    {   // errors
        VoUser::Config c1, c2, c3, c4, c5;
        CHECK(!VoUser::Parse("user=cms", c1).empty());
        CHECK(!VoUser::Parse("vo=cms", c2).empty());
        CHECK(!VoUser::Parse("vo=cms user=cms role=production", c3).empty());
        CHECK(!VoUser::Parse("vo=cms user=cms role=:cmsprod", c4).empty());
        CHECK(!VoUser::Parse("vo=cms user=cms bogus", c5).empty());
        VoUser::Config c6;
        CHECK(!VoUser::Parse(nullptr, c6).empty());
    }
    {   // VO list matching is exact, separated by spaces or commas
        CHECK(VoUser::HasVo("cms", "cms"));
        CHECK(VoUser::HasVo("dteam cms", "cms"));
        CHECK(VoUser::HasVo("dteam,cms", "cms"));
        CHECK(!VoUser::HasVo("cmsx", "cms"));
        CHECK(!VoUser::HasVo("", "cms"));
        CHECK(!VoUser::HasVo(nullptr, "cms"));
    }
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::puts("all VoUser checks passed");
    return failures ? 1 : 0;
}
