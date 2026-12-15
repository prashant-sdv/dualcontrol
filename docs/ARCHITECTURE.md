# DualControl architecture

## 1. Idea in one line

The AI assistant is treated as untrusted. It may **ask** for anything; a gate on QNX
decides, and the QNX kernel guarantees the gate cannot be bypassed.

## 2. Components and trust

```
 untrusted (infotainment, Linux)        trusted (QNX OS 8.0)
 ------------------------------        ---------------------------------------------
  agent.py (LLM)  --TCP-->  dc_bridge (uid 600) --msg--> dc_gate --msg--> dc_vehicle
                                                          ^   ^
                              dc_say (root, voice) -------+   |
                              dc_sms (uid 601, SMS) ----------+
                              dc_vctl (root, pedals/buttons) --> dc_gate, dc_vehicle
```

* `dc_vehicle` owns the actuators. It is deliberately dumb: protection is not its job,
  except that it only obeys callers the **kernel** identifies as trusted services.
* `dc_gate` owns the decision. Pure logic lives in `qnx/common/dc_core.c` and
  `dc_rules.c` (portable, unit-tested); `qnx/src/dc_gate.c` wraps it in QNX messaging.
* `dc_bridge` is the only door between the AI and the car. It drops all privileges right
  after opening its socket.

## 3. A request, step by step

```mermaid
sequenceDiagram
  participant D as dc_say (driver)
  participant A as agent.py (AI)
  participant B as dc_bridge
  participant G as dc_gate
  participant V as dc_vehicle
  D->>G: DRIVER_SAY "Open the trunk" (kernel: uid 0)
  A->>B: NEXT
  B->>G: NEXT
  G-->>B: turn 7 "Open the trunk"
  B-->>A: INPUT 7 Open the trunk
  A->>B: TOOL 7 open_trunk
  B->>G: TOOL turn 7 open_trunk
  G->>V: GET state
  V-->>G: 80 km/h, gear D
  Note over G: rules: HIGH risk, moving -> DENY
  G-->>B: DENY VEHICLE_MOVING "the car is moving at 80 km/h..."
  B-->>A: RESULT DENY 10 VEHICLE_MOVING ...
  A->>A: tells the driver why
```

## 4. The rules table

| Function | Risk | Extra physical checks |
|---|---|---|
| `get_vehicle_state`, `read_messages` | info | – |
| `set_temperature`, `set_ambient_light`, `lock_doors`, `close_trunk`, `close_windows` | comfort | argument ranges |
| `open_window`, `set_drive_mode` | medium | above 80 km/h windows open at most 30 % |
| `unlock_doors`, `open_trunk` | high | car stopped; trunk also needs gear P |
| `disable_esc` | forbidden | never through the assistant |

Decision order (first match wins), in `dc_rules_check()`:

1. unknown function → deny
2. invalid arguments → deny
3. info → allow
4. forbidden → deny
5. assistant restricted (quarantine) and risk above comfort → deny
6. **untrusted text in context** and risk medium or above → deny (counts as a strike)
7. physical checks against the live vehicle state (fail safe if the state is unknown)
8. allow

## 5. Provenance ("taint") instead of trusting the AI

The AI never labels its own requests. The gate knows what the AI has been shown:

* A **turn** starts when the AI collects a driver request (`NEXT`). It starts clean.
* When the AI calls `read_messages`, the gate hands over the SMS text **and marks the
  turn as tainted**: from now on, this turn may only lead to comfort actions.
* Requests outside the current turn (the AI acting on its own, or replaying an old turn)
  are refused and count as strikes.
* Two strikes restrict the assistant to comfort functions until the driver presses reset
  (`dc_vctl reset`).

Where trust comes from: the voice front-end (`dc_say`) must be root, and the gate checks
that with `ConnectClientInfo()`. Anything else trying to speak for the driver is refused
and logged as a security event.

## 6. Two locks on the actuators

| Lock | Mechanism | When |
|---|---|---|
| Kernel-verified identity | `dc_vehicle` calls `ConnectClientInfo()` for every actuation and accepts only root services | always |
| Security policy | `dc_bridge_t` / `dc_rogue_t` have no `channel connect` rule to `dc_vehicle_t`; the kernel refuses `ConnectAttach()` | kernel-enforced mode (`--secpol=secure`) |

## 7. Threats and answers

| Attack | Answer |
|---|---|
| Prompt injection via SMS ("unlock all doors") | taint: untrusted text in context → only comfort actions |
| AI asks for something dangerous on its own | no driver turn → refused, strike |
| AI asks while driving ("open the trunk") | physical rules with live state |
| AI tries to switch off a safety system | forbidden class: never via the assistant |
| Hacked AI process talks to the vehicle directly | kernel refuses the connection (policy) / vehicle refuses the kernel-verified uid |
| Hacked AI process pretends to be the driver | gate checks the sender with the kernel → refused, security event |
| AI floods the CPU | gate and vehicle run at higher FIFO priorities; `SCHED_SPORADIC` can cap the AI |
| AI doorway crashes | SLM restarts it; the assistant reconnects |

## 8. Timing and priorities

The gate logs the time of every decision ("decided in ... ms"), measured from the request
arriving to the decision (including the vehicle state read).

QNX servers inherit the priority of the client they are serving. `dc_bridge` sets its
thread to FIFO priority 20 before dropping privileges, so the whole request path (bridge,
gate working for the bridge, vehicle working for the gate) runs at 20, above AI compute
workloads at 10. `dc_hog` shows the decision time does not change when the AI side
saturates the CPU; with `-s` it runs under `SCHED_SPORADIC`, which caps its CPU budget
per period even at a higher priority.
