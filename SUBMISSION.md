# Devpost submission text (draft)

**Project name:** DualControl

**Tagline:** The in-car AI can ask. Only QNX can act.

**Category:** Automotive & Mobility

**Built with:** QNX OS 8.0 (SDP 8.0), C, QNX message passing, QNX security policies,
SLM, mkqnximage, QEMU, Python, OpenAI-compatible LLM APIs (e.g. Ollama)

---

## Inspiration

AI assistants that can act on the car are arriving in production vehicles. They are
helpful, but they can be fooled: a text message or a web page can carry hidden
instructions (prompt injection). Today the safest answer is to keep the AI away from
vehicle functions. We wanted the AI to help *and* the car to stay safe.

## What it does

DualControl puts a safety gate on QNX between the AI and the car. The AI can request
heating, windows, doors or the trunk. The gate decides using three things: the risk of
the function, the live vehicle state, and where the request came from. If the AI has
just read an SMS, that turn can only lead to comfort actions, so hidden instructions in
the message cannot unlock the doors. After repeated unsafe attempts the assistant is
limited to comfort functions until the driver resets it. And because the gate is the
only path to the actuators, a fully hacked AI process still cannot move anything: the
QNX kernel refuses its connection, or the vehicle rejects its kernel-verified identity.

## How we built it

* Three QNX services in C (vehicle controller, gate, AI bridge) and small tools for voice
  input, SMS and the driver's controls, all talking through native QNX message passing
  (`name_attach`, `MsgSend/MsgReceive/MsgReply`).
* The gate logic (rules table, provenance tracking, strikes) is portable C with unit tests.
* Kernel-verified identity with `ConnectClientInfo()`; a QNX security policy that gives
  the AI side no right to connect to the vehicle; FIFO priorities and `SCHED_SPORADIC`
  for timing; SLM for automatic restart.
* The assistant is a Python agent that works with any OpenAI-compatible LLM using tool
  calling, plus a deterministic scripted mode for recording.
* Everything runs in a QEMU VM built with `mkqnximage`; snippets bake the demo into the image.

## Challenges

* Designing provenance that the AI cannot forge: the AI never labels its own requests;
  the gate tracks what the AI was shown.
* Keeping the gate strict without being useless: comfort requests still work while the
  assistant is restricted, and the driver can always ask directly.
* Building a full-system security policy: we used policy generation, then checked that
  the AI side has no route to the vehicle.

## Accomplishments

* A real prompt-injection attack blocked end to end on QNX, with the reason explained to
  the driver.
* The bypass attempt blocked by the kernel, not by application code.
* Every safety decision took 0.010-0.016 ms (10-16 microseconds) on QNX OS 8.0 in a QEMU VM,
  measured by the gate itself ("decided in" in the gate log).

## What we learned

QNX's microkernel design maps directly onto AI safety: if every component is an isolated
process and the only way to act is a message the kernel can attribute and filter, then
"the AI can ask, only QNX can act" becomes something the system enforces rather than
something the AI promises.

## What's next

* Move the assistant into a Linux/Android guest under QNX Hypervisor and replace TCP with
  a virtio or SOME/IP channel.
* Run the gate on QNX OS for Safety 8.0, which QNX states is binary compatible with SDP 8.0.
* Derive the rules table from ISO 26262 hazard analysis and ISO/SAE 21434 threat analysis.
* A red-team mode that fires hundreds of injection variants and reports how many the
  AI obeyed versus how many reached the car (target: zero).

## Note on tools

If the hackathon rules ask for it, disclose here which parts were written with AI
coding assistance.
