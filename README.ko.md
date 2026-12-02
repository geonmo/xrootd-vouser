# xrootd-vouser

XRootD(6 이상) 기본 X509/VOMS 인증에 **규칙 하나만** 더하는 작은 플러그인 두 개입니다.
xrootd-multiuser 서버용입니다.

> VOMS VO 가 `<vo>` 이고 DN 이 grid-mapfile 에 **없는** 클라이언트는
> 엔티티 이름을 `<user>`(또는 VOMS 역할별 계정)로 받습니다.

나머지는 모두 기본 플러그인이 처리합니다.

| 클라이언트 | 판단 주체 | 결과 |
|---|---|---|
| grid-mapfile 에 등록된 DN + VO `cms` | gsi `-gridmap` / `http.gridmap` | 해당 로컬 계정 |
| 미등록 DN + VO `cms` | **xrootd-vouser** | `cms` (Role=production 등은 `cmsprod`) |
| VO `cms` 없음(호스트 인증서 포함) | libXrdVoms `vos=cms` 필수 | 거부 |
| SciTokens / Macaroon | XrdAccSciTokens / XrdMacaroons | 변화 없음 |

권한 판단은 XrdAcc(`acc.authdb`)와 토큰 플러그인이, 파일 접근 uid 전환은
xrootd-multiuser 가 엔티티 이름으로 합니다.

플러그인이 필요한 이유: 미등록 DN 은 이름이 DN 해시(gsi)나 추출기가 넣은 값(HTTP)으로
남아 유닉스 계정이 아니고, 기본 옵션으로는 대체 계정을 지정할 수 없습니다.

## 플러그인

| 라이브러리 | 지시어 | 프로토콜 |
|---|---|---|
| `libXrdSecEntityVoUser-6.so` | `sec.entitylib` | xroot(gsi) — gsi 가 gridmap·VOMS 를 처리한 뒤 로그인마다 한 번 호출, `gridmap.name=1` 이 없을 때만 이름 변경 |
| `libXrdHttpVoUser-6.so` | `http.secxtractor` | HTTPS — 실제 추출기(`libXrdVoms.so`)를 감쌈. XrdHttp 가 추출기 **뒤에** `http.gridmap` 을 적용하므로 등록 DN 은 로컬 계정으로 다시 바뀜 |

두 플러그인 모두 거부하지 않습니다. VO 가 없을 때의 거부는 `-vomsat:2`(gsi)와
`http.secxtractor required`(HTTP)가 합니다.

## 인증 채널·설정 순서·기본 플러그인의 한계

처리 순서(xroot gsi·HTTPS 각각), 지시어를 넣는 순서와 이유, 기본 플러그인만으로
"미등록 DN + VO → cms" 를 만들 수 없는 이유는 [README.md](README.md) 1~3절에 자세히 있습니다.
요약:

- xroot: gsi(인증서 검증 → libXrdVoms `vos=cms` 필수 → grid-mapfile `-gmapopt:1`)
  → `sec.entitylib` VoUser → `ofs.authlib`(Macaroons → SciTokens → acc.authdb) → multiuser.
- HTTPS: `http.secxtractor required` VoUser(내부에서 libXrdVoms 호출) → `http.gridmap`
  (등록 DN 이면 덮어씀) → 토큰·acc.authdb → multiuser.
- 기본 옵션의 한계: `-gmapopt` 에 대체 계정 지정이 없음, grid-mapfile 패턴은 해시 순서로
  검사·VO 를 못 봄, AUTHZVO 는 등록 계정까지 덮어씀, GMAPDN 은 공백 DN 불가·결과가
  우선됨, XrdHttp 는 매핑 훅이 없음, acc.authdb 는 계정을 바꾸지 않음.

## 옵션

```
vo=<vo> user=<계정> [role=<역할>:<계정>[,...]] [debug]
HTTP 만: xtractor=<라이브러리> -- <그 라이브러리의 인자>
```

`role` 은 첫 FQAN 의 역할과 비교합니다(`grpopt=usefirst`).
예시는 [`configs/xrootd-vouser.sample.cfg`](configs/xrootd-vouser.sample.cfg).

## 빌드

```
dnf install xrootd-server-devel xrootd-private-devel openssl-devel cmake gcc-c++
cmake -S . -B build -DBUILD_TESTS=ON && cmake --build build && ctest --test-dir build
```

EL9 / OSG xrootd 6 용 RPM 은 GitHub 릴리스에 첨부됩니다(워크플로 `rpm-xrootd6`, `rpm/ci-build.sh`).

## 라이선스

Apache-2.0, Copyright 2026 KISTI-GSDC.
