# xrootd-vouser

Two small XRootD (>= 6) plugins that add **one rule** to the stock X509/VOMS
authentication of an [xrootd-multiuser](https://github.com/opensciencegrid/xrootd-multiuser) server:

> A client whose VOMS VO is `<vo>` and whose DN is **not** in the grid-mapfile
> gets the entity name `<user>` (or the account given for its VOMS role).

Everything else is done by the plugins shipped with XRootD:

| Client | Who decides | Result |
|---|---|---|
| DN in grid-mapfile, VO `cms` | gsi `-gridmap` / `http.gridmap` | its local account |
| DN not in grid-mapfile, VO `cms` | **xrootd-vouser** | `cms` (`cmsprod` for Role=production, ...) |
| no VO `cms` (incl. host certificates) | libXrdVoms `vos=cms`, required | rejected at login |
| SciTokens / macaroons (no X509) | XrdAccSciTokens / XrdMacaroons | unchanged |

Neither plugin authenticates, authorizes or rejects anybody. They only rename
the entity of an already authenticated X509 client.

| Library | Directive | Protocol |
|---|---|---|
| `libXrdSecEntityVoUser-6.so` | `sec.entitylib` | xroot (gsi) |
| `libXrdHttpVoUser-6.so` | `http.secxtractor` (wraps `libXrdVoms`) | HTTPS / WebDAV |

## 1. Authentication channels

An xrootd-multiuser server decides two things for every client: **who** it is
(the entity name, which xrootd-multiuser uses as the Unix account for all file
access) and **what** it may do (the authorization plugins). The two protocols
reach the entity name by different code paths, so each needs its own hook.

### 1.1 xroot (port 1094/1095), X509 proxy

```
client ──TLS + gsi handshake──▶ XrdSecProtocolgsi
   │  1. proxy chain verified (-ca, -crl)
   │  2. VOMS: -vomsfun:libXrdVoms.so -vomsfunparms:vos=cms|grpopt=usefirst
   │           fills vorg / role / grps from the primary FQAN;
   │           -vomsat:2 = the login FAILS when there is no cms attribute
   │  3. grid-mapfile: -gridmap:<file> -gmapopt:1
   │           exact DN found  → name = account, attribute gridmap.name=1
   │           DN not found    → name = DN hash, login continues
   ▼
XrdSecServer: sec.entitylib chain  (once per login, after gsi)
   │  4. libXrdSecEntityVoUser: prot == gsi, no gridmap.name=1, vorg has cms
   │           → name = cms, or role=<role>:<account> for the FQAN role
   ▼
per request: ofs.authlib stack (last "++" line is called first)
   │  5. XrdMacaroons → XrdAccSciTokens → XrdAcc (acc.authdb)
   ▼
ofs.osslib: xrootd-multiuser
      6. setfsuid/setfsgid to request.name (tokens) or name;
         unknown account or uid < multiuser.minuid → denied
```

Token clients on xroot (`ztn`) skip steps 1–4 (`prot` is not `gsi`); their
account comes from the token plugins (`request.name`).

### 1.2 HTTPS / WebDAV (port 2880), X509 proxy

```
client ──TLS (client cert)──▶ XrdHttpProtocol::HandleAuthentication
   │  1. certificate chain verified (http.cadir)
   │  2. http.secxtractor = libXrdHttpVoUser
   │        2a. calls the real extractor libXrdVoms (vos=cms|grpopt=usefirst)
   │            → fills vorg / role / grps; fails when there is no cms VO,
   │              and "required" makes XrdHttp drop the connection
   │        2b. VO cms found → name = cms (or the role account)
   │  3. http.gridmap <file>  (runs AFTER the extractor)
   │        exact DN found → name = account   (overwrites 2b)
   │        DN not found   → name from 2b is kept
   ▼
per request: Authorization header → authz CGI (http.header2cgi)
   │  4. XrdMacaroons → XrdAccSciTokens → XrdAcc (acc.authdb)
   ▼
xrootd-multiuser (as for xroot)
```

A request without a client certificate (token only) skips steps 2–3: the
connection is anonymous (logged as `nobody`) and the token plugins decide
everything. Macaroons issued over HTTPS (`POST` with
`application/macaroon-request`) carry the entity name of the X509 client that
asked for them.

## 2. Configuration, in order

See [`configs/xrootd-vouser.sample.cfg`](configs/xrootd-vouser.sample.cfg) for
a complete fragment. The order rules:

1. **gsi** (`sec.protocol ... gsi`, one line) needs all of
   `-gridmap:<file> -gmapopt:1 -vomsfun:/usr/lib64/libXrdVoms.so
   -vomsfunparms:vos=cms|grpopt=usefirst -vomsat:2`.
   `-gmapopt:1` (try the map, do not fail) is required: with `2` unmapped DNs
   are rejected before the plugin can run.
2. **`sec.entitylib .../libXrdSecEntityVoUser.so vo=cms user=cms role=...`**
   inside `if exec xrootd` (cmsd reads the same file and would load it too).
   Several `sec.entitylib` lines form a chain; this plugin first calls the one
   listed before it, then applies its rule, so list it **last**.
3. **`http.gridmap <file>`** — the same grid-mapfile as gsi.
4. **`http.secxtractor required .../libXrdHttpVoUser.so vo=cms user=cms role=...
   xtractor=libXrdVoms.so -- vos=cms|grpopt=usefirst`**.
   XrdHttp loads only one extractor, so this line *replaces* the usual
   `http.secxtractor libXrdVoms.so ...`; everything after ` -- ` is passed to
   libXrdVoms unchanged. Keep `required`: it is what rejects clients without
   the VO on HTTPS.
5. **`ofs.authlib`**: `++ libXrdAccSciTokens.so` then `++ libXrdMacaroons.so`
   (the last line is called first) on top of XrdAcc (`acc.authdb`,
   `ofs.authorize`). xrootd-vouser adds no authlib.
6. **`ofs.osslib ++ libXrdMultiuser.so`** as the last osslib line
   (multiuser outermost), with `multiuser.minuid/mingid` matching your
   accounts.

Use the same `vo=`, `user=` and `role=` on both plugins so that xroot and
HTTPS map a client identically. Each fallback account (`cms`, `cmsprod`)
must exist as a Unix account with a uid ≥ `multiuser.minuid`.

### Options

```
vo=<vo> user=<account> [role=<role>:<account>[,...]] [debug]
http only: xtractor=<library> -- <parameters of that library>
```

- `role` is compared with the role of the primary FQAN (`grpopt=usefirst`),
  e.g. `/cms/Role=production` → `production`. Unlisted roles get `user`.
- `debug` logs every renamed login.

### grid-mapfile

The standard format, one exact DN per line:

```
"/DC=ch/DC=cern/OU=Organic Units/OU=Users/CN=jdoe/CN=123456/CN=John Doe" jdoe
```

Use exact DNs only (no `^`/`$`/`+` patterns, see 3). Both gsi and XrdHttp
re-read the file every 10 minutes; no restart is needed.

## 3. Why the stock plugins are not enough

The stock plugins cover everything except the fallback account. Without it an
unregistered CMS user keeps the DN hash as its name, which is not a Unix
account, so xrootd-multiuser denies every file access — e.g. all AAA remote
reads by users who are not in the local grid-mapfile. The candidates checked
against the XRootD 6.2.1 sources:

| Stock option | What it does | Why it cannot give "unmapped + VO → cms" |
|---|---|---|
| gsi `-gmapopt` | 0/1/2/10/11 choose whether the map is used and whether a miss fails | No option names a fallback account: a miss either keeps the DN hash (1) or rejects (2) |
| catch-all pattern in the grid-mapfile (`^/ cms`) | XrdOucGMap pattern entries | Patterns are checked in hash-table order, so a catch-all can win over an exact DN; and patterns cannot look at the VO or role |
| gsi AUTHZVO (`-authzfun:libXrdSecgsiAUTHZVO.so`, `vo2usr`) | Sets the name from the VO | Runs after the grid-mapfile and overwrites the name unconditionally: registered users lose their local account |
| gsi GMAPDN (`-gmapfun:libXrdSecgsiGMAPDN.so`) | DN-pattern mapping function | Cannot parse DNs with spaces; its result is put in front of the grid-mapfile result, so the fallback wins over the registered account |
| XrdHttp `http.secxtractor libXrdVoms.so` + `http.gridmap` | VOMS attributes + exact DN map | libXrdVoms does not set a name, and XrdHttp has no mapping or authz function hook: an unmapped DN keeps a name that is not an account |
| XrdAcc `acc.authdb` with `o cms` / `g` rules | Authorizes by VO or group | Decides only *what* is allowed, not the Unix account multiuser switches to |
| voms-mapfile | FQAN → account | Not read by the stock XRootD server plugins |

xrootd-vouser therefore implements exactly that one missing step, at the
point where each protocol has already finished the stock grid-mapfile and VOMS
processing (`sec.entitylib` for xroot, an extractor wrapper for HTTPS), and
leaves VO enforcement, the grid-mapfile and authorization untouched.

## 4. Logs

```
Config VoUserHttp: VO cms -> cms, Role=production -> cmsprod ... unless http.gridmap maps the DN; extractor libXrdVoms.so (vos=cms|grpopt=usefirst)
XrootdBridge: xrdtest.1:33@host login as xrdtest     registered DN
XrootdBridge: cms.2:33@host login as cms             unregistered DN, VO cms
sysHandleAuthentication: Failed extracting required VOMS info for DN: <DN>   HTTPS client without the VO
```

## 5. Build

```
dnf install xrootd-server-devel xrootd-private-devel openssl-devel cmake gcc-c++
cmake -S . -B build -DBUILD_TESTS=ON && cmake --build build && ctest --test-dir build
```

RPMs for EL9 built against OSG xrootd 6 (`6.2.1-1.1.osg25up.el9`) are attached
to the GitHub releases (workflow `rpm-xrootd6`, script `rpm/ci-build.sh`).

## License

Apache-2.0, Copyright 2026 KISTI-GSDC.
