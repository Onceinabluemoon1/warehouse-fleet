# What this project takes from ARES

ARES (CSCI 513, team of 5) was a three-UAV search system that kept flying
through LiDAR outages. It ended with one open problem: in 3 of 9 swarm runs two
UAVs came closer than the 3 m separation rule, because nothing in the system
owned UAV-to-UAV spacing (the pairwise separation filter was switched off).

This project carries ARES's supervision ideas into a grid warehouse fleet, and
makes robot-to-robot separation a property of the design instead of a filter
bolted on afterwards.

## Mapping

| ARES | warehouse-fleet | Where |
| --- | --- | --- |
| Trust score with Nominal / Degraded / Quarantined modes, and a hold before returning to Nominal | `LinkMonitor`: telemetry age gives Nominal / Degraded / SafeStop, and recovery needs several consecutive fresh samples | Milestone 1 |
| Hub reassigns work away from a quarantined UAV | Gateway stops assigning to a Degraded robot and reassigns the tasks of a SafeStop robot | Milestone 4 |
| Braking governor: speed capped so the vehicle can stop inside the free distance it can still trust | Movement lease: a robot may only enter cells it holds an unexpired lease for; with no renewal it stops at the end of the lease | Milestone 2 |
| Pairwise separation (open problem, filter disabled) | Cell reservation table (DynamoDB conditional writes): a cell has at most one holder at a time, so two robots cannot occupy or cross into the same cell. Checked as an invariant in every fault trial | Milestones 3 and 4 |
| Scenario matrix: intermittent outage, blackout, three gust levels, fixed seed, pass/fail per criterion | Scenario matrix: intermittent telemetry loss, link blackout, restart, three delay/jitter levels, fixed seeds, pass/fail per criterion | Milestones 2 and 4 |
| Results table that reports every criterion separately | Same: completion, reservation conflicts, stale-command executions, recovery time, travel | Milestone 4 |

## Not carried over

- The sparse U-Net scan reconstruction. Grid robots here report position, not
  LiDAR scans, so there is nothing to reconstruct.
- UAV dynamics, wind models, Gazebo and Simulink. A Gazebo view through a ROS 2
  bridge stays optional.
- Any ARES code. ARES was team work in Python and MATLAB; everything here is
  written from scratch in C++.

## The claim this lets the project make

ARES showed that quarantining a faulty vehicle is not collision avoidance: the
healthy vehicle flew past the parked one too closely. Here the same fault
scenarios are replayed against a design where separation is enforced by
reservation, and the result to report is the number of reservation conflicts
across all fault trials. The target is zero, and the test suite is what shows it.
