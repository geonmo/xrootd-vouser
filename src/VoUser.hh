// Copyright 2026 KISTI-GSDC
// SPDX-License-Identifier: Apache-2.0
//
// Shared by the two "VO fallback user" plugins (libXrdSecEntityVoUser for
// xroot, libXrdHttpVoUser for HTTPS). They implement exactly one rule on top
// of the stock XRootD authentication:
//
//   an X509 client whose VOMS VO is <vo> and whose DN was NOT mapped by the
//   grid-mapfile gets the entity name <user>, or the account given for its
//   VOMS role in role=<role>:<account>,... (the role of the primary FQAN when
//   the VOMS extractor runs with grpopt=usefirst).
//
// Everything else stays with the stock plugins: the grid-mapfile (gsi
// -gridmap / http.gridmap) maps registered DNs to local accounts, the VOMS
// extractor (libXrdVoms, vos=<vo>, required) rejects clients without the VO,
// and XrdAcc (acc.authdb) / SciTokens / Macaroons authorize.
#ifndef XRD_VOUSER_HH
#define XRD_VOUSER_HH

#include <cstring>
#include <map>
#include <sstream>
#include <string>

namespace VoUser {

struct Config {
    std::string vo;          // VO whose unmapped members get `user`
    std::string user;        // fallback account
    std::map<std::string, std::string> roles;   // VOMS role -> account
    bool        debug = false;
    std::string rest;        // http: everything after "--" (inner extractor parms)
    std::string xtractor;    // http: inner extractor library
};

// Parse "vo=<vo> user=<user> [role=<role>:<account>[,...]] [debug]
//        [xtractor=<lib>] [-- <inner parms>]".
// Returns an error message, or "" on success.
inline std::string Parse(const char *parms, Config &c)
{
    std::string s = parms ? parms : "";
    std::string::size_type dd = s.find(" -- ");
    if (dd != std::string::npos) {
        c.rest = s.substr(dd + 4);
        s.erase(dd);
    } else if (s.size() >= 2 && s.compare(s.size() - 2, 2, "--") == 0) {
        s.erase(s.size() - 2);
    }
    std::istringstream in(s);
    std::string tok;
    while (in >> tok) {
        if (tok == "debug")                  c.debug = true;
        else if (tok.rfind("vo=", 0) == 0)   c.vo = tok.substr(3);
        else if (tok.rfind("user=", 0) == 0) c.user = tok.substr(5);
        else if (tok.rfind("xtractor=", 0) == 0) c.xtractor = tok.substr(9);
        else if (tok.rfind("role=", 0) == 0) {
            std::istringstream rl(tok.substr(5));
            std::string pair;
            while (std::getline(rl, pair, ',')) {
                std::string::size_type c2 = pair.find(':');
                if (c2 == std::string::npos || c2 == 0 || c2 + 1 == pair.size())
                    return "bad role mapping '" + pair + "' (want <role>:<account>)";
                c.roles[pair.substr(0, c2)] = pair.substr(c2 + 1);
            }
        }
        else return "unknown parameter '" + tok + "'";
    }
    if (c.vo.empty())   return "vo=<vo> is required";
    if (c.user.empty()) return "user=<account> is required";
    return "";
}

// Account for a client of the VO: the one given for its role, else `user`.
inline const std::string &UserFor(const Config &c, const char *role)
{
    if (role) {
        auto it = c.roles.find(role);
        if (it != c.roles.end()) return it->second;
    }
    return c.user;
}

// Human-readable summary for the start-up log.
inline std::string Describe(const Config &c)
{
    std::string s = "VO " + c.vo + " -> " + c.user;
    for (const auto &r : c.roles) s += ", Role=" + r.first + " -> " + r.second;
    return s;
}

// XrdSecEntity::vorg may hold several VOs separated by spaces or commas.
inline bool HasVo(const char *vorg, const std::string &vo)
{
    if (!vorg) return false;
    std::string v(vorg);
    for (char &ch : v) if (ch == ',') ch = ' ';
    std::istringstream in(v);
    std::string tok;
    while (in >> tok) if (tok == vo) return true;
    return false;
}

} // namespace VoUser

#endif
