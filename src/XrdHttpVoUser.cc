// Copyright 2026 KISTI-GSDC
// SPDX-License-Identifier: Apache-2.0
//
// libXrdHttpVoUser: "http.secxtractor" plugin (HTTPS) wrapping a stock
// extractor (normally libXrdVoms).
//
//   http.gridmap <file>
//   http.secxtractor required /usr/lib64/libXrdHttpVoUser.so vo=cms user=cms
//                    role=production:cmsprod xtractor=libXrdVoms.so -- vos=cms|grpopt=usefirst
//                    (one line)
//
// XrdHttp runs the extractor first and the grid-mapfile lookup after it
// (XrdHttpProtocol::HandleAuthentication): a mapped DN overwrites the entity
// name, an unmapped one keeps whatever the extractor left. So this wrapper
// runs the inner extractor and, when it succeeded with VO <vo>, sets the
// entity name to <user> (or the account of its role, see VoUser.hh);
// registered DNs are then renamed by http.gridmap.
// With "required" XrdHttp rejects the connection when the inner extractor
// fails (libXrdVoms with vos=<vo> fails when the client has no such VO).

#include <cstdlib>
#include <cstring>
#include <string>

#include "XrdHttp/XrdHttpSecXtractor.hh"
#include "XrdOuc/XrdOucPinLoader.hh"
#include "XrdSec/XrdSecEntity.hh"
#include "XrdSys/XrdSysError.hh"
#include "XrdVersion.hh"

#include "VoUser.hh"

XrdVERSIONINFO(XrdHttpGetSecXtractor, httpvouser);
static XrdVERSIONINFODEF(compiledVer, httpvouser, XrdVNUMBER, XrdVERSION);

namespace {

class VoUserHttp : public XrdHttpSecXtractor {
public:
    VoUserHttp(XrdSysError *eDest, XrdHttpSecXtractor *inner, const VoUser::Config &cfg)
        : m_eDest(eDest), m_inner(inner), m_cfg(cfg) {}

    int GetSecData(XrdLink *lp, XrdSecEntity &sec, SSL *ssl) override
    {
        int rc = m_inner->GetSecData(lp, sec, ssl);
        if (rc == 0 && VoUser::HasVo(sec.vorg, m_cfg.vo)) {
            const std::string &user = VoUser::UserFor(m_cfg, sec.role);
            if (m_cfg.debug)
                m_eDest->Log(SYS_LOG_01, "GetSecData", "VO account unless gridmap maps the DN:",
                             user.c_str());
            free(sec.name);
            sec.name = strdup(user.c_str());
        }
        return rc;
    }
    int Init(SSL_CTX *ctx, int fd) override { return m_inner->Init(ctx, fd); }
    int InitSSL(SSL *ssl, char *cadir) override { return m_inner->InitSSL(ssl, cadir); }
    int FreeSSL(SSL *ssl) override { return m_inner->FreeSSL(ssl); }

private:
    XrdSysError        *m_eDest;
    XrdHttpSecXtractor *m_inner;   // never freed: lives as long as the server
    VoUser::Config      m_cfg;
};

} // namespace

extern "C" XrdHttpSecXtractor *XrdHttpGetSecXtractor(XrdHttpSecXtractorArgs)
{
    VoUser::Config cfg;
    std::string err = VoUser::Parse(parms, cfg);
    if (err.empty() && cfg.xtractor.empty()) err = "xtractor=<library> is required";
    if (!err.empty()) {
        eDest->Emsg("VoUserHttp", "configuration failed:", err.c_str());
        return nullptr;
    }

    // Loaded like XrdHttp loads its own secxtractor ("libX.so" -> "libX-<major>.so").
    XrdOucPinLoader *lib = new XrdOucPinLoader(eDest, &compiledVer, "secxtractorlib",
                                               cfg.xtractor.c_str());
    auto ep = (XrdHttpSecXtractor *(*)(XrdHttpSecXtractorArgs))(lib->Resolve("XrdHttpGetSecXtractor"));
    if (!ep) {
        eDest->Emsg("VoUserHttp", "cannot load extractor", cfg.xtractor.c_str());
        delete lib;
        return nullptr;
    }
    XrdHttpSecXtractor *inner = ep(eDest, confg, cfg.rest.c_str());
    if (!inner) {
        eDest->Emsg("VoUserHttp", "extractor initialization failed:", cfg.xtractor.c_str());
        return nullptr;
    }
    std::string msg = VoUser::Describe(cfg) + " unless http.gridmap maps the DN; extractor "
                      + cfg.xtractor + " (" + cfg.rest + ")";
    eDest->Say("Config VoUserHttp: ", msg.c_str());
    return new VoUserHttp(eDest, inner, cfg);
}
