# xrootd-vouser

Two small XRootD (>= 6) plugins that add **one rule** to the stock X509/VOMS
authentication of an [xrootd-multiuser](https://github.com/opensciencegrid/xrootd-multiuser) server:

> A client whose VOMS VO is `<vo>` and whose DN is **not** in the grid-mapfile
> gets the entity name `<user>` (or the account given for its VOMS role).

Everything else stays with the stock plugins:

| Client | Who decides | Result |
|---|---|---|
| DN in grid-mapfile, VO `cms` | gsi `-gridmap` / `http.gridmap` | its local account |
| DN not in grid-mapfile, VO `cms` | **xrootd-vouser** | `cms` (`cmsprod` for Role=production, ...) |
| no VO `cms` (incl. host certs) | libXrdVoms `vos=cms`, required | rejected |
| SciTokens / macaroons | XrdAccSciTokens / XrdMacaroons | unchanged |

Authorization stays with XrdAcc (`acc.authdb`) and the token plugins;
xrootd-multiuser switches the filesystem uid to the entity name.

Why a plugin is needed at all: without it an unregistered DN keeps the DN hash
as its name (gsi) or whatever the extractor set (HTTP), which is not a Unix
account, and the stock options cannot name a fallback account.

## Plugins

| Library | Directive | Protocol |
|---|---|---|
| `libXrdSecEntityVoUser-6.so` | `sec.entitylib` | xroot (gsi) — called once per login after gsi ran the gridmap and VOMS steps; renames the entity only when gsi did not set `gridmap.name=1` |
| `libXrdHttpVoUser-6.so` | `http.secxtractor` | HTTPS — wraps the real extractor (`libXrdVoms.so`); XrdHttp applies `http.gridmap` *after* the extractor, so registered DNs are renamed back to their local account |

Neither plugin rejects anybody; rejection without the VO comes from
`-vomsat:2` (gsi) and `http.secxtractor required` (HTTP).

## Options

```
vo=<vo> user=<account> [role=<role>:<account>[,...]] [debug]
http only: xtractor=<library> -- <parameters of that library>
```

`role` matches the role of the primary FQAN (`grpopt=usefirst`).
See [`configs/xrootd-vouser.sample.cfg`](configs/xrootd-vouser.sample.cfg).

## Build

```
dnf install xrootd-server-devel xrootd-private-devel cmake gcc-c++
cmake -S . -B build -DBUILD_TESTS=ON && cmake --build build && ctest --test-dir build
```

RPMs for EL9 against OSG xrootd 6 are attached to the GitHub releases
(workflow `rpm-xrootd6`, `rpm/ci-build.sh`).

## License

Apache-2.0, Copyright 2026 KISTI-GSDC.
