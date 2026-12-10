<!-- Sample output of tools/narrative/narrate.mjs for a simulated incident (host simulator: pumps A 1 mL/h and B 2 mL/h, line A blocked at 14 min 35 s). Simulated data, not a real patient or device event. -->

# Eddy incident report

**Incident report: Channel A alarm (RESIDUAL)**

**Summary:** Channel A raised a RESIDUAL alarm at 00:14:49 after the pump started, and its state changed to ALARM.

**What happened**
- At 00:00:00, both channels received a start command and began PRIMING. Channel A was set to 1.00 mL/h and channel B to 2.00 mL/h. Each had 20.00 mL left in a 20 mL syringe and 0.000 mL delivered.
- At 00:03:00, both channels reported primed and moved to RUNNING. Each showed 0.500 mL delivered and 19.50 mL left.
- At 00:14:49, channel A raised the alarm RESIDUAL and moved to ALARM at 1.00 mL/h. It showed 0.697 mL delivered and 19.30 mL left.
- The cause of the alarm is not recorded.
- Channel B has no entries after 00:03:00, so its state at the time of the alarm is not recorded.

**What to check**
- Look at the pump screen to confirm the current state of both channels, and note any alarm text.
- Follow channel A's line from syringe to patient end. Check for kinks, closed clamps, loose connections, or anything pressing on the tubing.
- Check that the channel A syringe is seated correctly and that the plunger is held securely in the drive.
- Confirm the syringe size and type set on the pump match the 20 mL syringe in use.
- Check channel B's line and syringe in the same way, since its status is not recorded.
- Biomedical engineering: download the full pump journal and inspect the channel A syringe drive and sensors.

> Check: every number above appears in the fact table below.

## Fact table (from the journal, verbatim)

| Time (since start) | Channel | What the pump recorded |
|---|---|---|
| 00:00:00 | A | Command: start |
| 00:00:00 | B | Command: start |
| 00:00:00 | A | State PRIMING at 1.00 mL/h, 0.000 mL delivered, 20.00 mL left in a 20 mL syringe |
| 00:00:00 | B | State PRIMING at 2.00 mL/h, 0.000 mL delivered, 20.00 mL left in a 20 mL syringe |
| 00:03:00 | A | State: primed |
| 00:03:00 | B | State: primed |
| 00:03:00 | A | State RUNNING at 1.00 mL/h, 0.500 mL delivered, 19.50 mL left in a 20 mL syringe |
| 00:03:00 | B | State RUNNING at 2.00 mL/h, 0.500 mL delivered, 19.50 mL left in a 20 mL syringe |
| 00:14:49 | A | Alarm: RESIDUAL |
| 00:14:49 | A | State ALARM at 1.00 mL/h, 0.697 mL delivered, 19.30 mL left in a 20 mL syringe |

Journal: 4787 records, 0 failed their checksum and were ignored. Written by anthropic/claude-sonnet-5.5 (openrouter) from the table only; not part of the pump's control system.
