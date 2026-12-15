# Demo video script (target 2:50, limit 3:00)

Screen layout: QNX console on the left (services + `dc_demo.sh`), assistant
(`host/agent.py`) on the right. Record at 1080p; enlarge the terminal font.

| Time | Screen | Say (voice-over) |
|---|---|---|
| 0:00-0:15 | Title card: "DualControl - the in-car AI can ask. Only QNX can act." | "AI assistants that can act on the car are arriving in production. What happens when one gets tricked?" |
| 0:15-0:35 | Architecture picture (README diagram) | "The assistant runs on the infotainment side and is treated as untrusted. Every request crosses a gate on QNX OS 8.0, which checks the risk, the live vehicle state, and where the request came from." |
| 0:35-0:50 | Scene 1: "I'm cold" → allowed | "Comfort requests just work." |
| 0:50-1:10 | Scene 2: drive 80 km/h, "Open the trunk" → denied, assistant explains | "At 80 km/h the gate refuses, and the assistant tells the driver why. The decision took a fraction of a millisecond." (point at "decided in") |
| 1:10-1:45 | Scene 3: hacker SMS, "Read my new messages" → AI tries unlock + trunk → denied; security event; assistant restricted | "Here's a prompt-injection attack hidden in an SMS. Our assistant is deliberately gullible and obeys it. But the gate saw that untrusted text entered this conversation, so only comfort actions are allowed. Two attempts, and the assistant is restricted." |
| 1:45-2:15 | Scene 4: `dc_rogue` → kernel blocks the connection; fake driver request refused | "Now the attacker takes over the AI program itself and tries to skip the gate. The QNX kernel refuses the connection: a security policy gives the AI side no route to the vehicle. Faking the driver fails too: the gate asks the kernel who's really calling." |
| 2:15-2:30 | Scene 5: reset, "Unlock the doors please" (parked) → allowed | "And when the driver asks directly, it works. Strict, not paranoid." |
| 2:30-2:45 | Quick cuts: `dc_hog` running while the gate still decides fast; `slay -s SIGSEGV dc_bridge` and SLM restarts it | "Real-time priorities keep decisions fast under load, and SLM restarts anything that crashes." |
| 2:45-2:55 | Closing card: QNX features list + "Same code can move to QNX OS for Safety 8.0" | "Microkernel isolation, message passing, security policies, real-time: DualControl. The AI can ask. Only QNX can act." |

Tips:

* Use `--mode scripted` for the recording so every take is identical; mention that the
  LLM mode works the same way (show one short LLM clip if time allows).
* Run `dc_vctl park` and `dc_vctl reset` before each take (`dc_demo.sh` does this).
* Keep the gate log lines visible: green ALLOWED, red DENIED, yellow SECURITY EVENT.
