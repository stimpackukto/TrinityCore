# STIMPACK PvP equipment power (phase 1)

The reusable `PvPBalance::GearScore::Calculate(Player const&)` API reads
equipped gear on the owning game thread. It does not modify players, apply
auras, or depend on a battleground. The scale is a custom equipment-power
proxy, not the original GearScore addon algorithm.

- 17 combat slots; shirts and tabards excluded.
- Uses the core's GetItemLevelIncludingQuality() implementation.
- Empty and broken items contribute zero.
- A single two-handed main-hand weapon counts for two slots; no double credit
  if an off-hand item exists.
- Full epic item-level 251 gear = 6000, including a normal two-handed setup.
- No gems, enchants, resilience, talents, or actual combat performance in v1.
- No persistent cache: callers can later own snapshot and refresh policies.
  Do not use live score alone to grant buffs; equipment stripping needs an
  anti-abuse policy in the future balance engine.
- CalculateItem returns rounded single-slot power; Calculate rounds only the
  final total, so summing rounded item values can differ slightly.

Validation cases for integration: empty gear = 0; shirt/tabard only = 0;
17 epic ilvl 251 slots = 6000; 15 other slots plus one two-handed ilvl 251
weapon = 6000; dual-wield with both slots occupied does not double count;
broken equipment contributes zero.

Phase 1 deliberately leaves all existing PvP and Tenacity behavior unchanged.
