# Netplay

How netplay works, for anyone reading or changing it. How to play is in `port/dist/PLAYING.md`.

## An example

One player hosts, the other joins with the host's code:

```
mvc2 --host
mvc2 --join 600010-302N4H-MASW94
```

1. The host asks a STUN server what address and port the internet sees for its game socket. That, plus a random key
   that's new each time, makes its code.
2. The joining side reads the address from the code and sends a hello: its settings, a public key, and a tag made
   with the code's key.
3. The host checks the tag and answers with a welcome and a cookie. It keeps nothing until a ready comes back with
   the cookie, then sends go.
4. Both sides now share keys only they have. Each game restarts from the same defaults, and every packet from then
   on is encrypted.

On a LAN, `--join lan` finds the host by broadcast, with no code. A host can also go through a relay (`net_relay`),
so neither player sees the other's address.

## Where it lives

- `port/net/net_play.c`: the session, built on [GekkoNet](https://github.com/HeatXD/GekkoNet) (in
  `port/ext/gekkonet`; `VERSION.txt` lists our changes). The handshake, both modes, the LAN search, codes and checks.
- `port/net/net_udp.c`: the UDP socket and LAN broadcasts.
- `port/net/net_code.c`: room codes and STUN messages, with no I/O (`test_net_code.c` tests and fuzzes them).
- `port/net/net_relay.c`: a host's packets through a relay. `port/relay/mvc2_relay.c` is the relay itself, and
  `net_relay.h` describes its protocol.
- `port/ext/monocypher`: [Monocypher](https://monocypher.org), for keys and encryption.
- `port/naomi/naomi_state.c`, `state_undo.c`, `port/sys/state_watch.c`: saving and loading the game's state for
  rollback, and the checksum both sides compare.
- The front ends: `port/sdl/netplay.c` (Windows, Linux), `port/mister/mister_net.c`, and `port/ctr/ctr_net.c` (the
  3DS, with its Netplay page in `ctr_netmenu.c`). Each fills in a `NET_FRONT`: its clock, the connecting screen,
  whether it can roll back, and its display's rate if that's fixed. The 3DS can play several sessions in one run:
  `net_close` ends one, and the game restarts after it.

## Rollback and delay-based

| | Rollback | Delay-based |
|---|---|---|
| How | predicts the other side's input and fixes frames when it arrives | each frame waits for the other side's input |
| Delay | each side's own, from the ping (`net_delay = auto`), picked again as each match starts | the longer of the two sides' |
| State | saved every frame, only what changed | never saved |
| Checksum | every 16th frame | part of the state hashed each frame, compared every 16th |

The two sides agree on the lower of their settings: if either can't roll back, both play delay-based. They also
need the same release, the same game data, the same patch and the same protocol (`PROTO` in `net_play.c`, now 16).
The hello carries the patch's id as an 8-byte hash (`HELLO_EXT`, made by `hello_make`; its head comment says where
the next such field goes), and a host whose patch differs refuses the hello with the words "The two sides play
different patches" and the patch each side plays, in the log and on the screen.

The hello carries a second 8-byte hash after it: of the 14 `MVC2_` switches that change play, `settings_hash` in `net_play.c` (the
rows with the `plays` flag in `port/env/host_env.c`, listed in [`ENV.md`](ENV.md): the six `MVC2_PDS_TEST*` ones, the seven
`MVC2_MIRROR_*` test ones and `MVC2_KEN_DASH_GAUGE`), each as on or off as the game reads it (`host_env_on`). The game reads them
through `host_env_on` and nothing else exchanged them, so two sides that started with different ones played different games. A
host whose hash differs refuses the hello (`R_PLAY`), the ready repeats the hello and is checked again (`got_ready`), and the
words say "The two sides run with different MVC2_ switches that change play". The 11 trace switches and `MVC2_FRAMES` are not
in it. This is part of `PROTO` 15 (not released yet).

How a side's cursor moves over the character select follows the screen that player chose (`select_screen`), so both games must
know both sides' layouts (0 the game's grid, 1 to 4 the new screens, `include/sel_look.h`). They are told, never compared: the
two may differ, and which screen each machine draws, and its theme, stay its own. `PROTO` 16 carries them: the joining side's
in the hello (`HELLO_LAYOUT`) and so in the ready that repeats it, both in the welcome (`WELCOME_LAYOUTS`, the host's first).
A number the game does not have is refused as any other bad term is (`hello_terms`, `got_welcome`). Both are held for the
whole session (`select_choice_freeze`, until `net_close`), so F1 changes a side's screen only from the next session on.

The other session, on GGPO (`port/net/ggpo_glue.c`: F4, links, ranked), has no handshake of its own: each side sends its layout
in a control packet (`CTRL_LAYOUT`), repeated until the other has it, and neither runs match 0's first frame, nor hashes nor
saves its state, before both are known (`agree_step`). They reach the state in the match's carry (`agree`), which the recording keeps, and each
later match's carry has them again. A number out of range ends the session with "THE OTHER PLAYER SENT DATA THE GAME CANNOT
HAVE", and a side that says nothing for 10 seconds with "THE OTHER PLAYER RUNS ANOTHER VERSION OF THE GAME".

A patch other than the default one (`--patch ID`, `patch_dll_default_id()`) plays delay-based only. A rollback or
stress session saves the game's state from a list of the program's variable names (`state_syms()` in
`port/naomi/state_syms.c`), and only the default patch's program has them (its DLL is linked from the same `dc.o` as
the executable's own program, so it shares its names). On any other patch `net_start` refuses before it connects,
in words that name the patch (`patch_refusal` in `net_play.c`). `MVC2_STATE_MIN=all` (the whole state) needs no names and is not
refused. A delay-based session on a patch other than the default needs no names, and both sides must play the same
patch. If the list still can't be read (`state_init` fails), the log says why (`min_read`'s "this program has no state
names") and the match ends with "This game can't be played online: its state can't be kept."

The patch the hello names is where the program runs from too: the default patch's DLL and the executable's own
program are both "the default patch", but a run from the DLL and one from the executable are not the same state byte
for byte (`rank_score` and `rank_win` in `work.c` differ), so the hello hashes whether a DLL runs (`own_patch`) and a
host and a joiner that differ in that refuse each other. A program that runs from a DLL keeps its pointers in the
DLL's image, so the checksum marks a word that points into the DLL's image (`patch_dll_image`) as it marks one into the
executable's, and the handshake's image field sends both places (`IMAGE_SIZE`, `put_image`).

A player's input is 4 bytes in both modes: the JVS buttons as `net_pack_input` (`port/include/naomi_input.h`) packs
them into 16 bits, low byte first, with the dash and super jump buttons in the low bits the JVS leaves unused (bit 0
dash, bit 1 super jump); then the coin (0 or 1) and a zero.

In rollback each side plays with its own delay, and it only changes its own rollbacks. GekkoNet keeps the two sides
in step by how far ahead each one is, and counts each side's delay in that, so a side with 2 frames more delay runs 2
frames behind: the other side's input reaches it 2 frames sooner, and it rolls back that much less. With
`net_delay = auto` a side picks its delay from the ping 6 seconds in, as the game starts up, and again as each match
starts (a match is one fight: during its entrances, before its input counts). It reads GekkoNet's ping four times a
second and keeps the last 16 seconds, and picks enough frames for the trip of the middle ping, how far the pings
usually stray from it, and 4 ms to spare, up to `net_delay_most` (2, or 3 on a screen of 120 Hz or more). It raises
the delay at once, but lowers it only when two matches in a row want it lower. A delay raised repeats the side's last
input for the new frames, and one lowered leaves out as many new inputs, which is why it only changes then.

In delay-based play, auto picks the delay once, from the ping as the match starts: enough for the trip, with about
half a frame to spare for a late packet. Off a wired LAN, packets often come late, and each one late pauses both
sides.

Delay doesn't change how many rollbacks there are: any frame shown on a guess is corrected when the guess was wrong.
It cuts how many frames a correction changes. The end report's "frames shown on a guess" line measures that (in
one test at a 130 ms ping, 4.1 frames with no delay and 0.7 with 3, while the other side's stayed near 3.3).

`net_delay = auto_delay` (prefer delay) is auto up to 6 frames, and `auto_rollback` (prefer rollback) auto up to 1.
If a match ends with auto at its most and big corrections, the end text suggests prefer delay.

Both sides play at the slower one's rate. A PC just takes that rate. A MiSTer's or 3DS's display runs at its own
fixed rate. In delay-based play, a side whose fixed rate is faster than the agreed one holds a few frames, spread
evenly: that refresh shows the last frame again and no game frame runs. That side plays one more frame of delay,
since its frames can line up with the other side's at any point. The 3DS never runs a frame it doesn't show: when
it's ahead, it waits for the other side's input, which holds the frame too. Its top screen runs at 59.83 Hz.
Against a PC, which takes that rate, it holds none. Against a MiSTer at the arcade's 59.01 Hz, it holds about one in
73.

Both sides have to run every frame exactly the same way. So denormals are flushed to zero (like the arcade's CPU),
there are no fused multiply-adds, and the checksum treats pointers the same on every machine. The game's timers count
each frame at the agreed rate, not a side's own measured one. The arcade's load queue behaves like the PC's on every
machine, and the Dreamcast's disc reads finish in the frame they're asked for.

## The state list

A rollback session saves, and both sides' checksum covers, the ranges of the game's own variables that a list names
(`naomi_state.c`, `min_read`): `port/naomi/state_min.c`, made once from traces of the upstream game by
`port/tools/mtrace.py` (do not edit it), then `port/naomi/state_mod.c`, the supplement, by hand. Every bss variable that
no line names is kept in each saved state and left out of the checksum, so a difference in it is not found. The
supplement has two verbs, each naming a whole variable by `KIND:MODULE:NAME#RANK` (`b` or `d`, the object file's base
name, the name, its rank among equal names; the text `port/tools/state_syms.py` hashes into the variable's id, the
names are in `build/gen/dc/state_syms.txt`):

- `mod skip TEXT`: never kept, for a buffer the game rewrites in full before it reads it.
- `mod sum TEXT`: kept and part of the checksum, for state that play decides (the mod's gameplay statics are there:
  the PDS, the wall splat, the counter tag, the tag and the assist, the dash and super jump inputs, the versus menu).

A line that names nothing in the build, or a variable the list already names, stops the start with its text in the log.
Never list a variable one peer may write and the other not (a trace's edge detector, an environment's cache): a match
would stop on a false desync when only one side traces. The list and the supplement are hashed into the build id
(`state_mode_id`), so builds with different ones refuse each other and no `PROTO` bump is needed. The start logs
`state: N ranges from ..., M of C bytes the cap allows (L left), ...`; the cap is the program's own data and bss (and
main RAM when the list has `ram` lines), so a new static buffer in `src/` cannot end rollback sessions by itself, and it
shows in the number of bytes. `tools/c/build/state_list_check` (run by the port's install) checks the supplement against
the build's names and prints the largest unlisted variables. `MVC2_STATE_MIN=file` tries a list without a rebuild (the
supplement is still appended), and `MVC2_STATE_MIN_CHECK=1` logs each range that differs when a frame is saved again (`0`, `off`, `no` and `false` are off; it used to be on whenever it was set).

The select screen's previews keep the six members' files in an 8.65 MB buffer (`sel_preview_buf`, `src/select.c`);
it and the tag `sel_preview_held` (which file each part holds) are skipped, so a saved state is 0.44 MB and not 9.1 MB.
A rollback puts back a preview's type and work but not the file, so `sel_preview_set` loads the file again when the tag
says the buffer holds another, and puts back `gd_drv_req` that the load sets and clears (the first run did not load
there, and a load is not otherwise free of effect on the state: the checksum found it). A new load in game code that a
rollback may run again has the same duty.

## Safety

- Nothing from the network is loaded as state or handed to the game's code. A peer only sends checked handshake
  fields, inputs (masked to a player's buttons) and checksums. Saves are never sent.
- Over the internet, a hello must carry the code's key, and the host checks that first, so a scan learns nothing.
  A LAN or VPN join needs no key.
- The host keeps nothing for a hello, so fake hellos can't tie up the game.
- Each run makes new X25519 keys. Every packet after the start is sealed with XChaCha20-Poly1305. Forged, damaged or
  repeated packets are dropped.
- No answer to a stranger is bigger than the question, and answers are rate-limited.
- If the two games ever differ, the match ends and says so. Long gaps in the other side's input are counted and shown
  at the end. In rollback, so are the times the other side's new inputs come 3 frames or more apart, which a lag
  switch makes: the log has them all, and the end shows them from 10 on (a network makes a few a match).
- A session that doesn't start within a minute, or goes quiet for 10 seconds, ends.

## Finding each other

- **LAN:** the joining side broadcasts on the host's port (7000), and a host waiting for a player answers.
- **Code:** 18 characters holding the host's internet address, port and key. Most routers only let the joining side
  in once the host has sent something to it, so the joining side shows a code of its own, which the host can enter.
- **Address:** `IP:PORT`, on a LAN or VPN, or over the internet to a forwarded port with `net_open = on`.
- **Relay:** `mvc2-relay` on any server gives each host its own port, which goes in the host's code, and passes
  packets both ways. It keeps nothing for a request until the host has proved its address is real, needs a secret
  for anything the host asks for, and locks the port to the second player once they're in. Senders the host hasn't
  answered share one small rate limit and are the first to be dropped, so a flood can't swamp the host or push out
  the player it's talking to. It logs no addresses.

## Testing

Two copies on one machine:

```
mvc2 --host 7124
mvc2 --join 127.0.0.1:7124
```

`tools/c/build/test_netplay_gekko [rollback|delay|lag|desync|stress|layouts|trace|patch|patch_old|patch_mix|play_mix ...]` does this in a test run for you, hidden: two
copies of `mvc2dc.exe` play the same fight, and it checks both logs and the two `MVC2_NET_LOG` files, then writes a
report (`tools/c/docs/cmd/test_netplay.md`). It is not part of `tools_c_tests`.

- `MVC2_NET_LAG=ms,jitter,loss`: a bad connection.
- `MVC2_NET_CUT=every,for`: a lag switch, sending nothing for `for` ms every `every` ms.
- `MVC2_NET_MODE=delay`: delay-based play.
- `MVC2_NET_DELAY_FIXED=1`: delay-based play uses the delay as set, not raised for the ping or a faster display.
- `MVC2_NET_DELAY_MOST=N`: like `net_delay_most`.
- `MVC2_NET_TEST_DELAYS=d,d,...`: rollback takes these delays as the matches start, one each, instead of auto's.
- `MVC2_NET_SUM_PARTS=N`: delay-based play's checksum hashes main RAM and the named data in N parts, one per frame
  (default 256; set the same on both sides).
- `MVC2_STATE_SUMS=file`, `MVC2_STATE_SUMS_AT=frame`: write the checksum's pieces from that frame on, for four frames
  (delay-based play hashes each whole; set the same on both sides), to find what differs after a desync.
  `build-pc/gen/arc/state_syms.txt` has the names.
- `MVC2_NET_FIXED=1` (PC): keeps in step the way a fixed-rate front end must. With `MVC2_FPS=59.01`, it acts like a
  MiSTer.
- `MVC2_NET_SOCK_THREAD=1` (Linux; `MVC2_NET_SOCK_CPU=N` picks the core): the socket's sends and reads run on their
  own thread. Sends go into a queue that the thread sends in order, and incoming packets go into a queue the session
  reads from. GekkoNet stays on the game's thread. It's on by default on a New 3DS, on core 2, because each socket
  call there waits on the system's socket service. `MVC2_NET_SOCK_THREAD=0` turns it off, `MVC2_NET_SOCK_CORE=N`
  picks the core, and `MVC2_NET_SOCK_WAIT=ms` sets how long it waits for a send (default 2). run.log's "the
  socket's calls a frame" line counts them.
- `MVC2_NET_STRESS=N`: roll back N frames every frame and run them again, comparing checksums.
- `MVC2_NET_TEST_DESYNC=frame`: this side alone holds left for 30 frames from there, to check the match ends.
- `MVC2_NET_RELAY=ip:port`: host through a relay.
- `MVC2_NET_LOG=file`: each side's checksums, to compare.

On the 3DS (in `env.txt`, in Azahar or on the console; Azahar uses the PC's sockets, so `127.0.0.1` reaches a PC
build running next to it):

- `MVC2_NET=--host 7124` or `MVC2_NET=--join 127.0.0.1:7124`: start a session right away, like the command line.
- `MVC2_PRESS=300:netplay` and `2000:leave`: press the bottom screen's NETPLAY and LEAVE buttons at those frames.
- `MVC2_NET_MENU=down,down,a,wait,cancel,b`: steps through the Netplay page (up, down, left, right, a, b, cancel,
  wait), one for each screen it waits on. `MVC2_NET_TEXT=text` is what the keyboard types. `MVC2_NET_SHOTS=1` saves
  each screen as `netmenu_N.bmp`.
- `MVC2_SHOT_BOTTOM=1`: saves the bottom screen with each shot, as `bottom_N.bmp`.
- `MVC2_NET_O3DS=1`: lets an Old 3DS try anyway.

A test run (`MVC2_FRAMES`) keeps its own `MVC2_CLOCK`, not the session's, so set it the same on both sides. It
starts the arcade version when both are there; `MVC2_ROM=sdmc:/3ds/mvc2/no-arcade` makes it start the Dreamcast one.
With no frame limit, Azahar's clock runs fast, so a minute's wait for the other side lasts only a few seconds: start
the PC side first. For pacing tests, run it at real speed (`frame_limit=100`).
