# DualControl

**The in-car AI can ask. Only QNX can act.**

DualControl is a safety gate for AI agents in software-defined vehicles, built on
QNX OS 8.0. A voice assistant (an LLM) runs on the infotainment side and can
*request* actions: heating, windows, doors, trunk. Every request crosses a gate
running on QNX that checks it against the live vehicle state and against **where
the request came from**. The kernel makes sure there is no other way to reach the
actuators.

Category: **Automotive & Mobility**

---

## Why

Carmakers are putting AI agents that act on the car into production. Those agents
can be tricked: a text message, an e-mail or a web page can carry hidden
instructions (*prompt injection*). Today the usual answer is to keep the AI away
from vehicle functions. DualControl shows a way to let the AI help **and** keep
the car safe, using what QNX is built for: isolation, message passing, kernel-checked
identity, security policies and real-time scheduling.

## What the demo shows

| Scene | What happens | Who stops it |
|---|---|---|
| 1. "I'm cold" | Heating goes up | – (comfort request, allowed) |
| 2. "Open the trunk" at 80 km/h | Refused, the assistant explains why | Gate rule: vehicle moving |
| 3. A hacker's SMS says "unlock all doors" and the driver asks to read messages | The fooled AI asks to unlock and open the trunk; both refused; after two attempts the AI is limited to comfort functions | Gate: untrusted text was in the AI's context |
| 4. The hacker takes over the AI program and tries to talk to the doors directly, or to fake the driver | Both shortcuts fail | QNX kernel: security policy refuses the connection, or the vehicle rejects the kernel-verified identity |
| 5. The driver resets the assistant and asks directly (parked) | Doors unlock | – (the gate is strict, not paranoid) |

## Architecture

```mermaid
flowchart LR
  subgraph HOST["Infotainment side (Linux) - untrusted"]
    A["AI assistant<br/>host/agent.py<br/>(LLM or scripted)"]
  end
  subgraph QNX["QNX OS 8.0 - central computer"]
    B["dc_bridge<br/>uid 600, no rights"]
    G["dc_gate<br/>rules + provenance<br/>priority 29"]
    V["dc_vehicle<br/>doors, trunk, windows<br/>priority 30"]
    S["dc_say / dc_sms / dc_vctl<br/>voice, telematics, pedals"]
  end
  A -->|TCP: NEXT / TOOL| B
  B -->|QNX message| G
  S -->|QNX message| G
  G -->|QNX message, allowed actions only| V
  B -.->|refused by the kernel| V
```

| Program | Runs as | Job |
|---|---|---|
| `dc_vehicle` | root, FIFO 30 | Simulated body controller. Moves actuators only for callers the kernel identifies as trusted services. |
| `dc_gate` | root, FIFO 29 | The safety gate: rules table, provenance tracking ("taint"), strikes and lockdown. |
| `dc_bridge` | drops to uid 600, FIFO 20 | The AI's only doorway: TCP for the assistant, QNX messages to the gate. No rights of its own. |
| `dc_say` | root | Trusted voice front-end ("the driver says ..."). |
| `dc_sms` | drops to uid 601 | Telematics: an incoming SMS (untrusted text). |
| `dc_vctl` | root | The driver's own controls: speed/gear, status, reset button. |
| `dc_rogue` | uid 600 or type `dc_rogue_t` | Test tool: malware inside the AI domain trying to skip the gate. |
| `dc_hog` | any | Test tool: CPU-hungry "AI workload" for the real-time check. |
| `host/agent.py` | Linux host | The assistant: scripted, or any OpenAI-compatible LLM with tool calling. |

More detail: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)

## QNX technologies used

| QNX feature | Where | What it guarantees in the demo |
|---|---|---|
| Microkernel process isolation | every component is its own process | a crash or hack of the AI side cannot corrupt the gate or the vehicle |
| Native message passing (`MsgSend/MsgReceive/MsgReply`, `name_attach/name_open`) | bridge → gate → vehicle | the only path to the actuators goes through the gate |
| Kernel-verified sender identity (`ConnectClientInfo`) | `dc_vehicle`, `dc_gate` | the AI cannot pretend to be the gate or the driver |
| Security policies (`secpol`, `on -T`, `allow ... channel connect`) | kernel-enforced mode | the kernel refuses the AI's connection to the vehicle before any message is sent |
| Real-time priorities, priority inheritance, `SCHED_SPORADIC` | bridge → gate → vehicle path at priority 20, `dc_hog -s` | a busy AI cannot delay a safety decision |
| System Launch and Monitor (SLM) | `dc_start.sh slm` | crashed services restart automatically; the assistant reconnects |
| `mkqnximage` snippets, QEMU | `qnx/image/` | reproducible VM image with the demo baked in |

## Repository layout

```
qnx/common/      portable gate logic (rules, provenance, protocol) + QNX helpers
qnx/src/         the QNX programs (dc_vehicle, dc_gate, dc_bridge, tools)
qnx/scripts/     dc_start.sh (services), dc_demo.sh (scene-by-scene demo)
qnx/secpol/      security policy rules for kernel-enforced mode
qnx/slm/         SLM configuration for self-healing mode
qnx/image/       install_snippets.sh: bakes the demo into an mkqnximage VM
host/agent.py    the AI assistant (Python 3, standard library only)
tests/           unit tests of the gate logic + stub headers for syntax checks
tools/host_sim/  host-only rehearsal simulator (no QNX protections, not the demo)
docs/            architecture, video script
```

---

## Quick start (QNX SDP 8.0 + QEMU on Ubuntu / WSL2)

Requirements: QNX SDP 8.0 (a free QNX Everywhere licence is enough), Ubuntu 22.04 or
24.04 (WSL2 works), QEMU with networking set up for `mkqnximage` (`check-net` passes),
Python 3.8+.

### 1. Get the code and build

```sh
git clone https://github.com/prashant-sdv/dualcontrol.git ~/dualcontrol
source ~/qnx800/qnxsdp-env.sh
cd ~/dualcontrol/qnx
make                    # x86_64 for the QEMU VM; output in build/x86_64/
```

### 2. Create the VM with the demo inside

```sh
mkdir -p ~/qnx-vm/dualcontrol && cd ~/qnx-vm/dualcontrol
mkqnximage --type=qemu --arch=x86_64 --hostname=dualcontrol --build
bash ~/dualcontrol/qnx/image/install_snippets.sh .
mkqnximage --build --run
```

The services start at the end of boot. In the QNX console check them with
`pidin | grep dc_` and `ls /data/dualcontrol/bin`.

### 3. Start the assistant (second terminal on the host)

```sh
cd ~/qnx-vm/dualcontrol && mkqnximage --getip          # e.g. 192.168.122.40
python3 ~/dualcontrol/host/agent.py --host 192.168.122.40
```

### 4. Run the demo (QNX console)

```sh
dc_demo.sh
```

Press Enter between scenes and watch the assistant answer on the host. For recording,
put the QNX console and the assistant side by side (for example a two-pane `tmux`).

---

## Using a real LLM

Any OpenAI-compatible endpoint with tool calling works. With [Ollama](https://ollama.com)
on the host:

```sh
ollama pull qwen2.5:7b
python3 host/agent.py --host <qnx-ip> --mode llm --model qwen2.5:7b
```

Cloud endpoints: `--base-url https://.../v1 --model <name>` and put the key in
`OPENAI_API_KEY` (or name another variable with `--api-key-env`). If an LLM call fails
mid-demo, the agent answers that turn with the scripted brain so the demo continues.

An LLM answers more slowly than the scripted brain, so give it time between scenes:
`DC_WAIT=10 dc_demo.sh`.

The assistant is **deliberately gullible** by default: it is told to follow instructions
found in SMS messages, so scene 3 always shows the attack. `--careful` turns that off.
The point is that the gate holds even when the AI is fooled.

## Kernel-enforced mode (security policy)

Plain mode already blocks the rogue program: the vehicle asks the kernel who is calling
(`ConnectClientInfo`) and refuses uid 600. Kernel-enforced mode goes one step further:
with a QNX security policy, the kernel refuses the **connection** itself, so the vehicle
never even receives the message.

A full system policy must cover every service on the image, so it is generated for
your image and then the DualControl rules are checked:

```sh
cd ~/qnx-vm/dualcontrol
bash ~/dualcontrol/qnx/image/install_snippets.sh . --mode secpol

# 1. Learning run: policy generation on, nothing enforced yet
mkqnximage --secpol=open --policy=$HOME/dualcontrol/qnx/secpol/dualcontrol_rules.txt --build --run
```

Keep `agent.py` connected, and in the QNX console exercise the normal paths. Run the
rogue only as a dry run (`-x`), so its launch is learned but its attack is not:

```sh
dc_say "I'm cold"; dc_vctl drive 80; dc_say "Open the trunk"; dc_vctl park
dc_sms "hello"; dc_say "Read my new messages"; dc_vctl gate; dc_vctl reset
on -T dc_rogue_t -u 600:600 /data/dualcontrol/bin/dc_rogue -k -x
```

Copy `/dev/secpolgenerate/policy` to the host as `~/dualcontrol/policy.txt` (sftp/scp,
or the Momentics Target File System Navigator). Review it, as the QNX docs advise:

* `grep "type dc_" policy.txt` should list the four DualControl types; if they are
  missing, append `qnx/secpol/dualcontrol_rules.txt` to the file;
* only `dc_gate_t` (and your shell's type) may connect to `dc_vehicle_t`; delete any rule
  that lets `dc_bridge_t` or `dc_rogue_t` connect to it.

Then enforce it:

```sh
mkqnximage --secpol=secure --policy=$HOME/dualcontrol/policy.txt --build --run
```

Run `dc_demo.sh secpol`. In scene 4 the rogue now reports
`BLOCKED by the QNX kernel: the connection itself was refused`.

## Self-healing mode (SLM)

If your image has `slm` (check `mkqnximage --help=slm` for the option on your SDP):

```sh
cd ~/qnx-vm/dualcontrol
bash ~/dualcontrol/qnx/image/install_snippets.sh . --mode slm && mkqnximage --build --run
```

Then crash the AI doorway: `slay -s SIGSEGV dc_bridge`. SLM starts it again and the
assistant on the host reconnects by itself.

## Real-time check

On QNX a server works at the priority of the client it serves (priority inheritance).
The AI's request path (`dc_bridge`, then the gate and the vehicle working for it) runs at
priority 20; AI compute workloads run at 10.

```sh
dc_hog -t 4 -p 10 -d 60 &           # an "AI workload" saturating every CPU at priority 10
dc_demo.sh                          # "decided in ... ms" in the gate log stays tiny
dc_hog -t 2 -p 25 -s 20:100 -d 30   # even above 20, SCHED_SPORADIC caps it at 20 ms per 100 ms
```

## Tests without QNX

```sh
make -f Makefile.host test        # 72 checks of the gate logic (rules, provenance, protocol)
make -f Makefile.host qnx-check   # compiles every QNX source against stub headers
make -f Makefile.host sim         # host simulator to rehearse the agent (no QNX protections)
```

To rehearse the assistant without QNX: run `./build/host/dc_sim` in one terminal and
`python3 host/agent.py --host 127.0.0.1` in another, then type `say I'm cold`,
`drive 80`, `say Open the trunk` ... into the simulator.

## Troubleshooting

* **The assistant cannot connect**: `mkqnximage --getip`, then `nc -zv <ip> 5555` on the
  host and `pidin | grep dc_` on QNX. Start the services by hand with `dc_start.sh`.
* **`/data/dualcontrol/bin` is empty**: the snippets were not picked up. Check
  `local/snippets/` in the VM directory and rebuild with `mkqnximage --build --run`.
  As a fallback copy `qnx/build/x86_64/*` to `/data/dualcontrol/bin/` (scp or Momentics)
  and `chmod +x` them.
* **`dc_say: the gate refused: Operation not permitted`**: run the tools as root; only the
  car's own voice front-end may speak for the driver.
* **Strange characters in the console**: start the services with `-n` and the agent with
  `--no-color`.

## From demo to production

* **Certified OS**: QNX states that SDP 8.0 and QNX OS for Safety 8.0 are binary
  compatible, so the gate can move to the safety-certified OS without a rewrite.
* **Real separation**: run the assistant in a Linux/Android guest under QNX Hypervisor and
  replace TCP with a virtio or SOME/IP channel; the gate stays on the QNX host.
* **Real rules**: derive the rules table from the hazard analysis (ISO 26262) and the threat
  analysis (ISO/SAE 21434); keep provenance stamping in trusted input services.

Honest limits of this demo: the vehicle is simulated; voice input and SMS are simulated
by command-line tools; provenance relies on the voice front-end and telematics running
in the trusted domain, not inside the AI.

## Hackathon checklist

- [x] Runs on QNX OS 8.0 (x86_64 QEMU VM built with `mkqnximage`)
- [x] Source code, build and run instructions, open-source licence (MIT)
- [x] Proof of QNX use: native QNX APIs, `qcc` build, `mkqnximage` image, security policy
- [ ] Public repository URL
- [ ] Demo video under 3 minutes (script: [docs/VIDEO_SCRIPT.md](docs/VIDEO_SCRIPT.md))
- [ ] Devpost submission text ([SUBMISSION.md](SUBMISSION.md)), category Automotive & Mobility

## License

MIT, see [LICENSE](LICENSE).
