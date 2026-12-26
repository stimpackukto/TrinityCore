# RP 및 캐릭터 거래 배포

- 캐릭터 DB 연결에서 appdata.account_data의 조회 및 갱신 권한과 appdata.character_archive_log의 조회 권한이 필요하다. 로그인 DB 연결과 동일한 계정 데이터를 가리켜야 한다.
- characters, character_trade_listing, character_trade_log, character_banned, appdata.account_data가 모두 InnoDB여야 구매와 취소가 진행된다. 기존 처리 중 매물(status 3 또는 4)은 잔액, 거래 로그, 소유자를 대조한 뒤 별도로 정산한다.
- 커밋 응답이 끊기면 실제 커밋 여부가 불명확할 수 있다. 재시도나 수동 환급 전에 DB 거래 로그, 매물 상태 및 잔액을 확인한다. 기존 RP 과다 차감은 자동 보정하지 않는다.
- FCM 수신 서버가 X-FCM-Secret 헤더로 인증하도록 준비하고 기존 공개 인증값을 폐기한다. 새 값을 worldserver 프로세스 환경 변수 STIMPACK_FCM_SECRET에 설정한다. curl 8.3 이상이 필요하다. 환경 변수가 없으면 발송을 건너뛴다.
- 테스트 서버에서 동일 캐릭터의 재입찰과 즉시구매, 잔액 부족, 판매 취소, 거래 로그 쓰기 실패 시 롤백을 확인한다. 일반 경매의 RP 차감과 경매 저장은 별도 트랜잭션이므로 두 작업 사이의 서버 장애는 별도 대조가 필요하다.
