# Silver Samurai

- [x] Reverse beat with the lightning element on (Toki-Rai): his code chains every normal, on the ground and in either jump, through his super jump's chain, so the reverse beat penalty reads that chain wherever he is: 80% on the ground and in both jumps (`rbeat_chain_len`, `src/pl_com.c`; the user, 2026-12-14). With the other elements, or none, it reads the chain of where he is, as for everyone ([system.md](../system.md), Chains, cancels and reverse beat)
- [x] Cho-Shuriken in the air without the lightning element gives Shuriken, as it does without gauge. It used to give nothing and to cost him the jump's attacks and air special (`hshuriken_ck`, `src/s_pl2f.c`)
