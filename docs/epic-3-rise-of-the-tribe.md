# Epic 3 — Rise of the Tribe

Epic 3 builds on the four appointed leaders and the approved
[tribal design](tribal-redesign.md). The implementation is local to Ant and Cat.
King, Browser Goblin Camp and multiplayer remain outside this milestone.

## Warbands and progression

Each appointed leader has a collectively managed warband. Existing present
followers retain their stable slots, roles and earned practice. New recruits
are derived from the leader's earned practice, so they appear automatically
without purchases, individual inventory or new save slots. The first recruit
requires five practice-equivalents. Each subsequent recruit requires five more
than the previous one. Recruitment uses integer arithmetic and saturating
progress; population is independent of the number of sprites displayed.

The Chieftain may also appoint a recruited lieutenant when a position is
vacant. Positions 1, 2 and 3 require 25, 50 and 75 whole Chieftain
practice-equivalents respectively. Appointment requires an idle tribe, a
confirmed Chieftain role and an unused archetype. Recruited leaders use stable
position-bound IDs 65–67 and retain their own progression. Existing legacy
followers remain eligible through the original appointment flow.

The warband projection exposes population, trained legacy followers,
collective practice and base power. Existing follower roles contribute to
support. The original stable-slot roster remains the source for individually
trained followers. The scene renders at most two extra camp representatives,
rotating among warbands. Combined projected practice selects bedrolls, village
or fortified scenery at 50 and 200 practice-equivalents. Existing camp art
supplies tents, racks, fencing and a totem. These tiers are cosmetic.

## Battles and recovery

Duels and warband battles retain the existing leader activity flows. Tribal
battles require all four appointed leaders to be available and reserve the
whole tribe through fighting and any recovery. Players select Easy, Hard or
Deadly. The corresponding fixed enemy strengths are 55, 85 and 120. A single
player die and the combined power are frozen at departure. Tribal battles take
120 seconds per skull. A victory grants four quarter-credits per skull to each
leader and their existing followers. A defeat grants one quarter-credit and
starts a 240-second recovery. Recovery grants no additional credit. There is
no permanent loss, manual combat or automatic repeat.

The tribal scene uses existing sprites and bounded, depth-sorted actors.
It presents the saved outcome without changing combat calculations.
Warband battles also show up to four moving representatives of automatically
recruited followers using the existing class frames. These sprites have no
independent save slots or combat rolls.

## Verification and acceptance

- [x] [Host tests and coverage](https://github.com/sphillips-1/GoblinPet/actions/runs/52623401111)
  passed with 96.99% C++ host logic line coverage. Native renderer regressions
  ran separately from the gameplay coverage gate.
- [x] [Synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52623401130)
  passed. The [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52623769550)
  built both images with approval and deployment jobs skipped.
- [x] Source review and host regressions covered migration, save replay,
  timer continuity, recovery and existing active-activity cases.
- [x] [Signed OTA release](https://github.com/sphillips-1/GoblinPet/actions/runs/52625409848)
  for main `48930b1765001888d8f59dde2164a0e20e37799b` passed authenticated
  uploads and signed post-reboot device-seat checks on Ant and Cat.
- [ ] Inspect private-art previews and validate physical display, touch,
  save/power-loss recovery, storage capacity/wear and clock recovery on both
  devices. Running-image SHA attestation remains unverified.

Source integration and host fixtures alone do not establish physical
acceptance. Signed post-reboot checks verify device identity and status, not the
running image's SHA or hands-on gameplay behavior.
