// Copyright 2026 KISTI-GSDC
// SPDX-License-Identifier: Apache-2.0
//
// libXrdSecEntityVoUser: "sec.entitylib" plugin (xroot protocol).
//
//   sec.protocol gsi ... -gridmap:<file> -gmapopt:1
//                -vomsfun:libXrdVoms.so -vomsfunparms:vos=cms -vomsat:2   (one line)
//   sec.entitylib /usr/lib64/libXrdSecEntityVoUser.so vo=cms user=cms role=production:cmsprod
//
// XrdSecServer calls Process() once per xroot login, after gsi has run the
// grid-mapfile lookup and the VOMS extractor. For a gsi login whose VO is
// <vo> and whose DN was not found in the grid-mapfile (no gridmap.name=1),
// the entity name (the DN hash) is replaced by <user> (or the account of its
// role, see VoUser.hh). Nothing else is
// changed and no login is ever rejected here: -vomsat:2 already rejected
// clients without the VO, and authorization stays with acc.authdb.
//
// cmsd reads the same config file and also calls sec.entitylib, so the
// directive must be placed inside "if exec xrootd".

#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include "XrdOuc/XrdOucErrInfo.hh"
#include "XrdOuc/XrdOucPinObject.hh"
#include "XrdSec/XrdSecEntity.hh"
#include "XrdSec/XrdSecEntityAttr.hh"
#include "XrdSec/XrdSecEntityPin.hh"
#include "XrdSys/XrdSysError.hh"
#include "XrdVersion.hh"

#include "VoUser.hh"

namespace {

class VoUserPin : public XrdSecEntityPin {
public:
    VoUserPin(XrdSysLogger &lg, XrdSecEntityPin *prev)
        : m_eroute(&lg, "vouserpin_"), m_prev(prev) {}

    bool Configure(const char *parms)
    {
        std::string err = VoUser::Parse(parms, m_cfg);
        if (err.empty() && (!m_cfg.xtractor.empty() || !m_cfg.rest.empty()))
            err = "xtractor= and \"--\" are only for libXrdHttpVoUser";
        if (!err.empty()) {
            m_eroute.Emsg("Config", "configuration failed:", err.c_str());
            return false;
        }
        std::string msg = "unmapped gsi logins: " + VoUser::Describe(m_cfg);
        m_eroute.Say("Config ", msg.c_str());
        return true;
    }

    bool Process(XrdSecEntity &e, XrdOucErrInfo &einfo) override
    {
        if (m_prev && !m_prev->Process(e, einfo)) return false;
        if (strcmp(e.prot, "gsi") != 0) return true;           // tokens, unix, sss, ...

        std::string gm;
        if (e.eaAPI->Get("gridmap.name", gm) && gm == "1") return true;  // registered DN
        if (!VoUser::HasVo(e.vorg, m_cfg.vo)) return true;

        const std::string &user = VoUser::UserFor(m_cfg, e.role);
        if (m_cfg.debug)
            m_eroute.Log(SYS_LOG_01, "Process", e.tident, "unmapped DN, VO account", user.c_str());
        free(e.name);
        e.name = strdup(user.c_str());
        return true;
    }

private:
    XrdSysError      m_eroute;
    VoUser::Config   m_cfg;
    XrdSecEntityPin *m_prev;   // previous pin in the stack, not owned
};

} // namespace

// XrdSecServer looks up "SecEntityPin" with dlsym and calls getInstance()
// once per sec.entitylib line. Returning null aborts the server start-up.
class VoUserPinObject : public XrdOucPinObject<XrdSecEntityPin> {
public:
    XrdSecEntityPin *getInstance(const char *parms, XrdOucEnv &, XrdSysLogger &lg,
                                 XrdSecEntityPin *prev) override
    {
        std::unique_ptr<VoUserPin> pin(new VoUserPin(lg, prev));
        if (!pin->Configure(parms)) return nullptr;
        return pin.release();
    }
};

VoUserPinObject SecEntityPin;

XrdVERSIONINFO(SecEntityPin, vouserpin);
