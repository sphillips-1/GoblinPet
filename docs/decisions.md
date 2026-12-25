# Operating decisions

| Decision | Reason and consequence |
| --- | --- |
| Use GitHub Actions for releases | Reviewable source and deployment history. PRs target main; main releases use one automatic Cat/Ant job. Follow [deployment](deployment.md) for retries; no direct SSH deployment. |
| Keep gameplay device-side | Ant and Cat run their own game and saves. M920 is only the trusted build/OTA runner; King and Browser Camp are not release targets here. See [architecture](architecture.md). |
| Separate source and persistent/private data | A clean checkout must reproduce the build when authorized private inputs are available, without exposing game saves, private artwork, firmware images or credentials. |
| Keep device identities and save/content compatibility stable | Do not change firmware paths, save namespaces or established identifiers without an explicit compatibility plan. Version save, content and protocol independently. |
| Deploy both pets in a single workflow job, not an atomic update | Each pet independently passes signed identity and safe-state checks. One failure need not block the other; do not claim both succeeded if only one did. |
| Treat the dungeon swarm as presentation | [PR #9](https://github.com/sphillips-1/GoblinPet/pull/9) changes movement across travel and combat, not gameplay rules, outcomes or save formats. |

For a new decision, record the constraint, chosen approach, tradeoff and supporting issue or commit. Include discarded alternatives only when there is evidence for them.
