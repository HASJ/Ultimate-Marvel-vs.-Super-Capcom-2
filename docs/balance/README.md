# Balance

The mod's balance notes: one file for the battle system and one for each character that has changes or plans. The roadmap they belong to is [Ultimate Marvel vs Super Capcom 2.md](../Ultimate%20Marvel%20vs%20Super%20Capcom%202.md).

- Markers: `[x]` done, `[/]` done but not satisfactory yet, `[]` open, `[-]` not a priority now
- Inputs are in numpad notation

## Files

- [system.md](system.md): the rules every character plays by
- Capcom
  - [Akuma](capcom/akuma.md)
  - [Amingo](capcom/amingo.md)
  - [Anakaris](capcom/anakaris.md)
  - [Captain Commando](capcom/captain-commando.md)
  - [Dhalsim](capcom/dhalsim.md)
  - [Felicia](capcom/felicia.md)
  - [Guile](capcom/guile.md)
  - [Hayato](capcom/hayato.md)
  - [Jill](capcom/jill.md)
  - [Jin](capcom/jin.md)
  - [Ken](capcom/ken.md)
  - [M. Bison](capcom/m-bison.md)
  - [Morrigan](capcom/morrigan.md)
  - [Ruby Heart](capcom/ruby-heart.md)
  - [Ryu](capcom/ryu.md)
  - [Sakura](capcom/sakura.md)
  - [Servbot](capcom/servbot.md)
  - [SonSon](capcom/sonson.md)
  - [Strider Hiryu](capcom/strider-hiryu.md)
  - [Zangief](capcom/zangief.md)
- Marvel
  - [Doctor Doom](marvel/doctor-doom.md)
  - [Cable](marvel/cable.md)
  - [Colossus](marvel/colossus.md)
  - [Cyclops](marvel/cyclops.md)
  - [Gambit](marvel/gambit.md)
  - [Iron Man](marvel/iron-man.md)
  - [Juggernaut](marvel/juggernaut.md)
  - [Magneto](marvel/magneto.md)
  - [Omega Red](marvel/omega-red.md)
  - [Rogue](marvel/rogue.md)
  - [Sabretooth](marvel/sabretooth.md)
  - [Sentinel](marvel/sentinel.md)
  - [Shuma-Gorath](marvel/shuma-gorath.md)
  - [Silver Samurai](marvel/silver-samurai.md)
  - [Spider-Man](marvel/spider-man.md)
  - [Storm](marvel/storm.md)
  - [War Machine](marvel/war-machine.md)

## A character's file

- It lives in its company's folder, `capcom/` or `marvel/`, starts with a `# Name` heading with the character's name as the move editor shows it, and it is named after it in lower case with a dash for every run of other characters (`capcom/strider-hiryu.md`, `capcom/m-bison.md`)
- Under the heading, one top-level item per move, and under a move the changes
- The move editor's Save writes the changes it saves into the file of the character's company folder whose heading names the character, as done items that end in "(move editor)". It makes the file, and the folder, when the character has none. Lines without that ending are never changed by it
- When the editor makes a character's file, it adds that character's line to the list above, under Capcom or Marvel, in alphabetical order. When the line is already there, the list has no such group or this file is missing, it changes nothing and says so in its Output pane. A file made by hand gets its line by hand
