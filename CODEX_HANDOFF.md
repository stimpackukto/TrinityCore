# CODEX_HANDOFF — TrinityCore · GameLab · wow-dev · wow

## 현재 상태

2026-12-27 KST 기준. GitHub main을 읽은 시점의 코드와 사용자가 보고한 테스트 결과를 구분했다. 문서 커밋은 아래 기준점에 포함되지 않는다. 서버의 실제 HEAD, DB 업데이트 이력과 운영 배포 버전은 미확인이다.

| 영역 | 문서 작성 직전 확인한 main | 진행 상황 |
|---|---|---|
| TrinityCore 3.3.5 | stimpackukto/TrinityCore @ 83d8a90522d3e1092b8b05d793070c09cdd2150c | 암시장 개선 이후 일반 경매·캐릭터 거래·FCM 변경까지 GitHub 반영. 사절은 진단 중 |
| GameLab | stimpackukto/STIMPACK-GameLab @ 4e029db8720901d399bd1b72559a5d269b6362d5 | 공용 함수 중복 선언 방지와 로그아웃 복귀 경로 제한 반영 |
| wow-dev | WoW 웹 main @ d0fc307 | 개발·검증 경로. 모바일 패널, 길드 게시판, 방문 통계, 로그아웃 변경이 소스에 있음 |
| wow | WoW 웹의 운영 경로 | 개발본에서 검증한 변경 파일을 선별 복사하는 방식. 현재 두 경로의 일치 여부 미확인 |

## 다음에 할 일

1. **사절 재현** — 테스트 월드에서 삼지창 전후 체력, 49882의 방어력 적용 여부, 처치 인정 여부를 확인한다. 사용자가 보고한 약 50% 감소 문제는 아직 미해결이다.
2. **운영 반영 전 연동 검사** — RP 결제와 정산의 잔액·로그를 대조하고 FCM 송수신 인증 방식이 일치하는지 확인한다. 변경 전 반드시 대상 Realm과 DB를 대조한다.
3. **웹 회귀 검사** — 신뢰 기기 로그인 → WoW 진입 → 모바일 패널 → 로그아웃 → 재방문을 개발 경로와 운영 경로에서 각각 확인한다.
4. **전장 장시간 검증** — 정복의 섬의 빈 인스턴스 유지, 서버 재시작 복구, 거점별 습격, 성벽 표시를 확인한다. 이미 진행에 성공한 던전은 새 제보가 들어오면 재현한다.

이 문서는 공개용 개발 인수인계다. 서버별 경로, 미정산 사례와 배포 전 점검 세부사항은 접근 권한이 있는 WoW 웹 저장소의 같은 이름 문서에서 확인한다.

## 1. 작업 기준과 역할

- 사용자 작업 방식 — TrinityCore 저장소를 수정하고 테스트 서버에서 먼저 컴파일·게임 테스트를 거친 후 운영 서버용으로 컴파일한다. SQL은 직접 검토할 쿼리나 시작 시 실행되는 업데이트 파일을 선호한다.
- 웹은 GameLab 공용 영역과 WoW 전용 영역을 구분한다. WoW 변경은 wow-dev에서 확인 후 wow로 옮긴다. 로컬에서 빌드하고 서버에서는 npm을 실행하지 않는 방식이다.
- GitHub 커밋, 서버 소스 동기화, 컴파일·설치, DB 적용, 실제 게임/브라우저 통과, 운영 배포를 각각 기록한다. 아래의 ‘반영’은 GitHub 기준이다. 이전 테스트 통과는 현재 버전에 대한 재검증을 의미하지 않는다.
- 세 저장소의 기준 브랜치는 main이다. TrinityCore는 별도 요청이 없으면 main에 직접 반영한다는 사용자 지시가 있다. 다른 저장소의 직접 푸시 규칙, PR 의무, 커밋 형식, 자동 배포 정책은 미확인이다. 개인 로그, 덤프, 환경별 설정, 사용자 업로드를 문서나 커밋에 넣지 않는다.
- 공지는 날짜별 중복 없이 통합 목록으로 정리하고 실제 한글 퀘스트명을 쓴다. 패치노트 HTML 요청 시 div, 제목 태그, p 중심으로 작성한다. 내부 조사 문서에는 ID를 병기한다.

## 2. TrinityCore

### 사절 (The Emissary, 11626) — 미해결

북풍의 땅 비야 → 채찍파도 폐허 북쪽 빙산 아래 레비로스 → 카루크. 선행 흐름은 아버지의 유언 → 나즈잔의 삼지창 → 사절. 목표는 삼지창으로 약화한 뒤 플레이어가 직접 처치하고 1회 인정받는 것이다.

- 나즈잔의 삼지창 35850 → 주문 47170 → `src/server/scripts/Spells/spell_item.cpp`의 `spell_item_impale_leviroth::HandleDummy` → 대상 26452가 자기 자신에게 49882 시전 → `ResetPlayerDamageReq()`. 등록과 실제 테스트 DB의 주문 바인딩은 따로 확인한다.
- `!target->HealthBelowPct(95)`는 발동 전 체력 조건이다. 사용자는 95% 감소를 기대한다. 이전 조사에서 보고된 기본 수치 93의 실제 단위와 현 서버 DBC 값은 미확인이다. 이 조건을 바꿔도 피해량이 바로 바뀌지 않는다.
- 방어력 경감이 원인이라는 가설이 있다. `src/server/game/Spells/SpellInfo.h`의 `SPELL_ATTR0_CU_IGNORE_ARMOR`는 0x8000이다. `SpellMgr.cpp`의 spell_custom_attr 로딩과 `src/server/game/Entities/Unit/Unit.cpp`의 물리 피해 판정을 따라간다. 참고 이력은 https://github.com/TrinityCore/TrinityCore/issues/6734 이다.
- 원인이 확인되면 49882에만 기존 속성을 보존하며 비트를 추가하는 방안을 비교한다. 아직 적용되지 않았다. NPC 방어력 전체 변경, 전역 피해식 변경, 즉사 처리, 무조건 크레딧 지급은 피한다. 정확한 감소 목표는 실제 기본 동작을 확인한 후 결정한다.

후속 소스 검토 기준 `f042000`. 삼지창의 95% 조건은 시전 전 체력 검사이며, 코드는 49882를 대상 자신에게 시전시킨 뒤 플레이어 피해 요구량을 초기화한다. 일반 주문 피해 경로는 고정 피해 속성이 없고 물리 계열이며 방어력 무시 비트가 없을 때 방어력 경감을 적용한다. 이 경로를 확인했지만 테스트 Realm의 49882 효과, 주문 속성, 체력 변화는 미측정이므로 방어력 가설은 미확정으로 유지한다. 게임 코드와 SQL은 변경하지 않았다.

테스트 월드에서 먼저 실행할 읽기 전용 조회

```sql
SELECT DATABASE();
SELECT * FROM quest_template WHERE ID = 11626;
SELECT * FROM creature_template WHERE entry = 26452;
SELECT * FROM creature WHERE id = 26452;
SELECT * FROM item_template WHERE entry = 35850;
SELECT * FROM smart_scripts WHERE entryorguid = 26452 AND source_type = 0 ORDER BY id;
SELECT * FROM spell_script_names WHERE spell_id IN (47170,49882);
SELECT * FROM conditions WHERE SourceEntry IN (47170,49882);
SELECT entry, attributes, (attributes & 32768) AS ignore_armor
FROM spell_custom_attr WHERE entry IN (47170,49882);
```

테스트 GM 명령 후보는 `.go creature id 26452`, `.quest add 11626`, 아이템 누락 시 `.additem 35850 1`이다. 새 개체에 첫 사용, 반복 사용, 전투 이탈·리셋, 플레이어 마무리, 처치 카운트와 반납까지 본다. GM 보정이 없는 일반 캐릭터로도 확인한다.

### RP, 암시장과 거래

- 암시장 기준 커밋 `e43d41dec49f817da904d8c1672500dde16c8616`. `src/server/scripts/Custom/custom_blackmarket.cpp`의 `AuditBlackMarketBids`, `SettleBlackMarketAuction`, `DeliverBlackMarketWinner`, `SendRefundNotice`와 `src/server/game/Entities/Player/BlackMarketRefund.h`의 `BlackMarketRP::Initialize`, `Bids`, `Credit`, `FindToken`, `SettleExpiredToken`을 함께 확인한다. 우편 만료는 `src/server/game/Globals/ObjectMgr.cpp`와 `src/server/game/Mails/Mail.cpp`까지 추적한다.
- 신규 미낙찰 RP는 오프라인 계정에도 자동 환급하고 우편으로 안내한다. 기존 환급 아이템 823은 호환을 유지한다. 상태 0 대기, 1 낙찰, 2 기존 환급 토큰 발급, 3 환급 완료. 아이템 부재만으로 지급 여부를 판단하지 않는다. 중복·누락 의심 건은 REVIEW와 실제 잔액 기록을 대조한다.
- 시작 시 환급·낙찰 로그와 보조 Realm 입찰 테이블 초기화를 확인한다. 서버 재시작, 우편 만료, 토큰 중복 사용, 낙찰 우편 실패, DB 오류 후 재시도에서 계정당 환급과 경매당 보상이 한 번만 이루어져야 한다.
- 후속 커밋 `83d8a90`의 기준 문서는 `doc/settlement-deployment.md`. `src/server/game/Entities/Player/CustomRP.cpp`의 `SubtractRP`, `src/server/game/Handlers/AuctionHouseHandler.cpp`, `src/server/scripts/Custom/npc_custom_auction_full.cpp`, `character_trade.cpp`의 `HandleCharacterTradeBuy`, `src/server/database/Database/DatabaseWorkerPool.cpp`를 함께 본다.
- 일반 경매는 동일 캐릭터 재입찰 시 차액, 즉시 구매, 잔액 부족을 확인한다. RP 차감과 경매 저장 사이의 장애는 대조가 필요하다. 캐릭터 거래는 구매·취소 중 로그 실패 시 롤백, 판매자와 구매자 잔액 및 소유권을 대조한다. 커밋 결과가 불명확하면 중복 지급 전에 DB를 확인한다.
- `src/server/scripts/Commands/cs_misc.cpp`의 `CheckPortableServiceAccess`는 일반 유저의 .bank에 34252, .mailbox에 35351을 요구한다. 전투 중 거부, 성공 경로에서 1 RP 조건부 차감, 권한 예외를 유지한다. 직접 명령과 아이템 사용의 중복 차감 여부를 검사한다.

### 전장과 분쟁 지역

- 정복의 섬은 상시 입장·퇴장, 인원이 없어도 유지되는 단일 전장, 재접속, 양 진영 안전 본진과 독립 거점이 목표다. 사용자 보고로 입퇴장과 깃발 점령은 동작했다. 재시작 복구와 장시간 무인 운영은 별도 검증 대상이다.
- `src/server/game/Battlegrounds/Zones/BattlegroundIC.cpp`와 헤더의 `FindPersistentIsle`, `LoadPersistentNodes`, `SavePersistentNode`, `UpdateOutposts`, `NeutralizeOutpost`, `CreditOutpost` 및 `src/server/scripts/Northrend/IsleOfConquest/isle_of_conquest.cpp`가 출발점이다. 입장 문제는 BattlegroundMgr, BattlegroundQueue, BattleGroundHandler 경로까지 확인한다.
- 채석장·정제소·부두·격납고·작업장에 수비대와 독립 습격을 둔다. 설계 기준은 점령 시 대장 1명과 일반 5명, 전멸 시 중립화, 중립 수비대는 양측 공격 가능, 점령·방어 일일 목표 구분이다. 성벽 소실 제보 이후 `3dee627`에서 문 표시를 수정했다. 점령 후 시각 효과와 실제 통행 차단을 모두 재검사한다.
- `sql/updates/characters/3.3.5/2026_12_25_00_characters_persistent_isle.sql`, `sql/updates/world/3.3.5/2026_12_25_00_world_isle_regroup_npcs.sql`, 같은 world 디렉터리의 `2026_12_25_01_world_ioc_outposts.sql`을 확인한다. 수동 파일과 자동 업데이트의 이중 실행을 피하고 양쪽 DB의 updates 기록을 대조한다.
- 월드 점령 버프 후보는 능력치, 이동속도, 전투 자원 회복, 피해 감소·치명타, 받는 치유량이다. 수치와 운영 적용은 미확인이다. 알터랙 별도 구상의 최종 방향은 24시간 점령과 전투, 미승인 자원 사망 시 전량 드롭, 본진 교역소 승인 후 귀속이다. 시간 제한안은 보류했다. 정복의 섬에 이 규칙을 자동 적용하지 않는다.
- 겨울손아귀 AI 공성전차는 적 플레이어와 적 진영 차량을 대상으로 하고 아군, 토템, 펫, 일반 NPC를 제외한다. 차량 우선 처리 커밋 `fd89833`. `src/server/scripts/Battlefield/BattlefieldWG.cpp`의 `SelectEliteTarget`, `UpdateUnitTarget`, `src/server/game/Spells/Spell.cpp`에서 실제 피격 대상도 확인한다. 구조물 공격은 별도 경로다.

### 던전, 필드와 퀘스트 기록

| 항목 | 보존할 동작과 근거 | 검증 상태 |
|---|---|---|
| 옛 힐스브래드 구릉지 | `src/server/scripts/Kalimdor/CavernsOfTime/EscapeFromDurnholdeKeep/`의 호위, 스칼록, 인스턴스 진행. AzerothCore 이식 때 선택 불가 플래그와 MapRefManager API 차이로 컴파일 오류가 있었음 | 이후 사용자 진행 성공. 추가 제보 때 재검사 |
| 옛 스트라솔름 | 같은 CavernsOfTime 아래 `CullingOfStratholme/npc_arthas.cpp`의 아서스 소실 및 복구. 전용 GM 제어 제거 유지 | 사용자 진행 성공 |
| 용사의 시험장 | `src/server/scripts/Northrend/CrusadersColiseum/TrialOfTheChampion/`의 `instance_trial_of_the_champion.cpp` 단계별 전멸 복구와 `boss_black_knight.cpp`의 그리핀 경로 로드 순서 | 흑기사 소환 후 정지 수정 뒤 사용자 진행 성공 |
| 얼음 감옥 | `src/server/scripts/Northrend/zone_storm_peaks.cpp`, `npc_freed_protodrake`, 29708/29709. `sql/updates/world/3.3.5/2026_12_24_00_world_cold_hearted_proto_drake_flight.sql` | 상하 조작 복구 사용자 확인. 31일 공지 1번 후보 |
| 얼음왕관 호드 폭격기 | `src/server/scripts/Northrend/zone_icecrown.cpp`의 HordeBomberPhaseEvent와 `spell_icecrown_horde_bomber_fight_fire::FightFire`. 사망 후 재탑승 위상과 지상 대상 판정 유지 | 보호막·소화 로그 및 부대장 진행 성공 보고. 최신 수치 재검증 필요 |

- 호드 폭격기 31838은 보호막 59288 한 중첩으로 피격 1회 전량 흡수한다. 과거 50% 흡수 로그는 이전 버전이다. 충전 59061, 소화 61093. 잔여 피해가 있고 체력 80% 미만에서 화재 확률 25%, 내부 대기 10초, 소화 성공 목표 80%다. 화재는 누적되고 소화는 성공 시 한 곳씩 처리한다. 보호막이 중복 차감되지 않는지 확인한다.
- 폭격대 부대장 목표는 32179의 KillCredit1=32410 적용 후 진행됐다. 32771까지 일괄 변경하지 않는다. 스컬지 전쟁 기계 32154는 GUID 300108~300115로 사용자 수정 보고가 있었다. 자동 SQL과 실제 스폰 중복 여부를 먼저 대조한다. 과거 크래시와 GUID의 인과관계는 미확인이다.
- 필드 Z값은 제보 지역만 조사한다. 먼지진흙 습지대 용의 둥지에서 확인한 예는 4345, 스폰 30533이다. 문제 개체 7마리 삭제 요청이 있었지만 정확한 전체 GUID와 적용 여부는 미확인이다. 주변 저지대나 수중 스폰을 일괄 삭제하지 않는다.
- 파랄랄라 오그릴라는 기준 3936~3938, 축제 141, 변신 주문 25860 연결을 확인했던 조사 건이다. 완료 검증은 미확인이다. 회색 몹 25레벨 차이 선공 제한과 가방 제작 난이도 변경도 검토 단계로 둔다.

## 3. GameLab과 WoW 웹

### 공용 로그인과 오류 복구

- GameLab은 공용 홈, 게임 실행 화면, 인증과 공용 API를 맡는다. WoW는 게임 계정·캐릭터, 공지, 게시판, 서버 패널을 제공한다. 공용 인클루드가 두 영역에서 한 요청에 로드될 수 있다.
- 모바일 스와이프 작업 후 보고된 홈 HTTP 500의 로그에는 WoW 설정과 GameLab `includes/functions.php`의 `e()` 중복 선언이 있었다. `d35fc95`의 function_exists 보호를 유지한다. 이후 사용자가 같은 오류를 보지 못했다고 보고했다. 로그인 유무와 두 로드 순서에서 재확인한다.
- `sql/google_trusted_devices.sql`과 `includes/google_trusted_device.php`의 `gamelab_trusted_issue`, `gamelab_trusted_restore`, `gamelab_trusted_forget`을 함께 관리한다. 반복 로그인 방지가 목적이다. 해시 저장과 로그아웃 시 폐기를 유지한다. `index.php`에서 복구, `auth/logout.php`에서 폐기 후 허용된 경로로 복귀한다.
- 게임 실행 페이지는 공통 메뉴·광고와 게임별 실행 방식을 함께 검증한다. ACARS의 전체 화면, Hedgewars 개별 PHP 래퍼, IndependenceFront 공용 레이아웃을 구분한다. 신규 콘텐츠와 캐시 변경은 비로그인/로그인 화면, 모바일, 광고 여백, 갱신 직후 오래된 내용 노출을 점검한다. 로그인별 내용은 공유 캐시에 섞이지 않게 한다.

### wow-dev와 wow

- 개발 경로와 운영 경로가 달라서 로그인 후 복귀, 메뉴, 직접 URL, 새로고침, 이미지 경로를 양쪽에서 검사한다. 개발본에서 동작하는 링크가 운영 주소로 빠지지 않는지 본다.
- 모바일은 메인 ↔ 서버 패널 전환, 좌우 스와이프와 버튼, 세로 스크롤, 링크 탭을 같이 유지한다. 데스크톱의 양쪽 고정 광고는 화면 여백에 맞추고 본문 확대가 사이드바까지 번지지 않게 한다.
- 새소식과 패치노트는 댓글을 제거한 상태를 유지하고 상세 보기와 편집은 보존한다. 일반 게시판의 댓글 수와 추천 버튼, 길드 게시판의 소속·등급별 접근을 별도로 본다. 게임 가이드에서 기존 특성 계산기로 이동할 수 있어야 한다.
- 상점의 서버지원 분류 3 검색, 후원 완료 상태별 집계, 아이템 지급 결과 모달, 장비 슬롯 한글명, 버그 댓글·자유 게시판·미션 이벤트 이미지의 과거 URL이 회귀 검사 대상이다. 파일 이동이나 일괄 경로 치환은 데이터를 백업하고 실제 존재 여부부터 확인한다.
- 방문 집계와 길드 게시판이 공용 DB 연결 상태를 바꾸지 않는지 확인한다. 권한 검사는 목록과 개별 글, 댓글, 수정·삭제 요청에서 각각 검증한다. 휴면 캐릭터 보관/정리는 계정 화면, 실제 정리 작업, 로그 기준이 일치하는지 확인한다. 과거 기준 변경 이력만으로 삭제를 실행하지 않는다.

## 4. 서비스 연동과 검증

- FCM 호출은 `custom_blackmarket.cpp` 등의 `SendFcmCategory` → `CustomRP.cpp` → GameLab `api/community/fcm/send_category.php` → FCM 순서다. 서버 설정 이름은 `STIMPACK_FCM_SECRET`, 인증 헤더는 `X-FCM-Secret`이다. curl 8.3 이상이 필요하며 환경 변수 누락 시 발송을 건너뛴다. 테스트 Realm의 암시장 알림 제외를 유지한다.
- GitHub 기준 송수신 방식의 일치 여부를 배포 전에 점검한다. 수신 측이 헤더 인증을 지원하는지 확인한 후 송신 측을 전환한다. 기존 인증값 교체 여부와 실서버 발송 성공은 미확인이다. 인증값을 URL, 문서, 셸 기록이나 로그에 남기지 않는다.
- GameLab main `77e565b`에 FCM 수신 헤더 지원을 추가했다. PHP에 `STIMPACK_FCM_SECRET`을 설정하면 헤더만 검사하고, 설정 전에는 기존 `FCM_TEST_SECRET` 요청 방식을 유지한다. 전환 전에 기존 호출자를 점검하고 양쪽 프로세스에 동일한 새 값을 설정한다. GitHub 반영을 확인했으며 PHP 구문 검사, 운영 배포 및 실제 발송은 미검증이다.
- DB와 재시작 검증은 테스트에서 수행한다. 웹은 변경 PHP 파일의 구문 검사 후 실제 세션·권한·응답 코드와 오류 로그를 확인한다. 소스 파일과 SQL 외에 DB 권한, 설정, 서버 프로세스의 환경 변수까지 한 묶음으로 확인한다.

### 205dca6 재점검 결과

소스 검토에서 확인한 미해결 항목이다. 기존 SQLite 분리 검사는 통과했다. 아래 조건은 실제 서버에서 재현해야 한다.

- 일반 경매의 보증금 대기 목록은 AuctionEntry 포인터를 저장한다. 보증금 처리 전 취소·즉시구매로 RemoveAuction이 객체를 삭제하면 대기 목록에 무효 포인터가 남는다. PendingAuctionProcess는 잔액 부족이나 차감 실패 시 목록을 정리하지 않아 250ms 주기로 재시도할 수 있다. 등록 확정 전에 결제하고 실패 시 물품과 잔액을 함께 복구하는 경로를 검토한다.
- 암시장 SpawnNPC는 등록 건수가 0이어도 BroadcastSpawn을 실행한다. 비동기 INSERT의 성공 여부도 확인하지 않는다. 실제 등록 확인 후 개장하도록 검토한다. CustomRP의 FCM 백그라운드 호출은 HTTP 오류를 기록하지 않는다.
- 정복의 섬 GuardCount는 4명으로 설계상 6명과 차이가 있다. NPC 습격 시작 전에 점령 거점의 수비대가 전멸하면 UpdateOutposts가 중립화 분기를 건너뛴다. 깃발 상호작용 전 상태와 습격 중 전멸을 비교한다.

## 5. 작업을 이어갈 때

```bash
git status --short --branch
git rev-parse HEAD
git log -1 --format='%h %s'
git diff --check
```

위 명령은 대상 저장소별로 실행한다. 변경 파일과 서버의 기존 작업을 확인한 뒤 필요할 때만 `git pull --ff-only origin main`을 사용한다. 분기된 이력이나 로컬 변경을 강제로 덮지 않는다. 원격 URL과 환경 설정을 공유할 때는 인증값을 제거한다.

- 테스트 기록 양식 — 일시(KST), 저장소·SHA, 대상 Realm/경로, 변경 파일과 SQL, 실행한 검사, 관찰 결과, 미검증 항목, 운영 반영 여부, 복구 기준점.
- 운영 반영 전 이전 바이너리와 변경 대상 웹 파일, 관련 DB 백업을 확보한다. SQL이 적용된 상태에서는 코드만 되돌려도 호환되는지 검토한다. RP 정산 결과는 별도 대조한다.
- 이번 인수인계 갱신은 GitHub 코드와 커밋, 기존 문서, 사용자 보고를 대조했다. 실제 서버 로그인, 전체 빌드, MySQL 적용·장애 주입, 게임 플레이, 브라우저 통합 테스트 및 운영 배포는 실행하지 않았다. 정확한 서비스 유닛, 빌드 플래그와 설치·재시작 명령, 현재 운영 버전은 미확인이다.
