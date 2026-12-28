# Troubleshooting notes

## A remote session sees old instructions

Check the repository, branch, latest commit and upstream. The old CYD workspace or Homelab checkout can contain historical Goblin Village material, not the current dedicated firmware. Use the [startup steps](context.md). A feature branch may not include recent main changes.

## A PR passes but firmware has not been built

The [public workflow](../.github/workflows/ci.yml) intentionally has no private art bundle, runner credentials or hardware access. Full firmware compilation and OTA verification happen on the M920 in the [release workflow](../.github/workflows/deploy.yml). Report each validation level separately.

## One device is unavailable during OTA

Check each device's signed preflight and post-reboot status independently. After the split workflow cutover, re-run only the failed device job; its previous approved source SHA and release fingerprint must still match the private bundle. Use an explicit target-only dispatch for a new release, not a silent rebuild on retry. A partial pair update is possible; never treat failure as proof neither device was updated. Consult [deployment](deployment.md), and use authenticated identity rather than trusting an old IP alone.

## Wireless recovery and physical reset

The [backlog](../TODO.md) records that Ant previously required a hardware reset and that externally accessible reset access is outstanding. Note current firmware/reconnect behavior and evidence before diagnosing a new incident. Do not erase NVS or change provisioning to recover routine connectivity.

## A successful deployment is not physical acceptance

The pipeline validates images and signed device state, but the runbook documents the limits of running-image attestation. Inspect both displays and touch controls separately; report save and gameplay checks with their actual scope.
