# Script: the story from first minute to last

Design for tickets 080, 086-089 and the first-hour work (2026-12-22). Story frame: [STORY.md](STORY.md). Fights:
[BOSSES.md](BOSSES.md). Places: [STRONGHOLDS.md](STRONGHOLDS.md). Numbers: [BALANCE.md](BALANCE.md). Villagers:
[RELATIONSHIPS.md](RELATIONSHIPS.md).

**[Fact]** was read in the code. Everything else is a proposal. All text here is original.

## 0. How text works
- **The box** holds 2 lines of 28 characters, one box per player. Only the talking player stops; the world runs on
  **[Fact]**. Today a line is one fixed string per role.
- **Notation:** `Speaker: first line | second line`. Several boxes in a row are pages; "A" turns the page.
- **Allowed characters [Fact]:** letters, digits and `. : - / \ _ ? % < > ! , '`. No quotes, brackets or plus sign.
- **Tokens,** filled in when the page opens. The longest value counts toward the 28:

| Token | Value | Longest |
|---|---|---|
| `{town}` | Village name | 12 |
| `{name}` | A villager's name | 12 |
| `{fort}` | Root fort, Spore keep, Sunken fort, Cloud tower, Haunted manor, Old fortress, Magma citadel | 13 |
| `{way}` | left, right | 5 |
| `{n}` | Distance in steps (1 step = 1 tile), rounded to 50 | 4 |
| `{deep}` | "near the top", "halfway down", "very deep", "in the sky" | 12 |
| `{k}` | Keys still missing | 1 |

- Old fortress is stronghold 6's short name; "Ruined fortress" is too long for the box.
- Lines live in one table: speaker, story step, trait, pages. A small test checks length and characters.

## 1. The story in short
Deep below everything burns the **Underhearth**, the warm heart of the world. It makes roots grow, springs run and winds
blow. Bowser has built his castle around it and keeps its warmth for himself. He locked the castle with **seven keys** and
gave them to his crew, so that nobody could take them all.

The land isn't dying. It is getting colder, stiller and darker, one gift at a time. Each key you win brings a gift back.
Bowser answers with raids, because every key you hold is one he has lost.

- **Tone:** warm and a little silly. The minions are proud, not evil. Loss comes from the world: a villager who dies stays
  dead.
- **Nobody is chosen.** You turned up, you can dig, and you stayed.
- **The princess doesn't appear.** This is the villages' story, and they help to end it.
- **It never blocks play.** Every step can wait forever.

### What the keys mean
| # | Key | Gift that returns | In the world |
|---|---|---|---|
| 1 | Root | Growth | Every village plants a flower bed; berries regrow one day faster in village fields |
| 2 | Spore | Comfort | Inns serve free bread once a day |
| 3 | Tide | Water | Village fields water themselves |
| 4 | Sky | Wind | Star wells: every village now has one that works |
| 5 | Lantern | Light | Lamps burn in village streets; night spawns stop inside villages |
| 6 | Stone | Strength | Village walls and doors take raiders twice as long to break |
| 7 | Ember | Fire | Village guards carry torches and fight with double HP |

The gifts apply to all villages in the world, are pure functions of the keys held, and need no extra save data. They also
balance the harder raids. **Boss rewards are separate** (BALANCE §6): keys help the world, rewards help the player.

## 2. The quest system
**One goal at a time, worked out from the story state. No journal, no accept button, no saved quest list.**

- **Goal line:** under the clock, up to 28 characters, for 5 seconds when it changes, and always in the inventory.
- **Arrow:** a small mark at the screen edge points to the goal when it has a place. It can be turned off.
- **Pick:** a player can choose any known stronghold as the goal in the inventory. Each player has their own.
- **Order of goals:** the first unfinished step in §3 for new players; then the lowest stronghold not yet beaten; then the
  gate; then Bowser; then none.

```text
{fort}: {n} {way}
Goal: Find {fort}
Goal: Open the great gate
Goal: Face Bowser
Goal: Live well.
```

**Requests (optional).** Each day one resident per village may want something: an item and a count from a short table by
role, chosen by the hash of seed, villager and day. Bring it: relationship points, and 1.5 times the trader's price. It
expires at dawn. Saved: one "done today" bit per villager record (R1). That is the whole system.

## 3. The first ten minutes
**Two changes to today's start [Fact]:** players begin beside the nearest village, not at column 0, and with 3
berries, not
with an empty bag. Nothing else is given: making the first tools is the lesson.

The in-game day lasts 10 minutes and night falls after 6, so the first night is part of the lesson. No raid can happen on
the first two nights.

| Time | Goal line | What it teaches | Done when |
|---|---|---|---|
| 0:00 | `Goal: Talk to {name}` | Move, jump, talk. The guide waits 10 steps away | First talk |
| 0:30 | `Goal: Dig 8 stone, 4 dirt` | Break. Dirt goes quickly, stone slowly | Both held |
| 1:30 | `Goal: Make a bench` | The craft page | Bench held |
| 2:00 | `Goal: Place your bench` | Place | Bench stands |
| 2:30 | `Goal: Make a furnace` | More stone: going down, and climbing back with placed blocks | Furnace stands |
| 4:00 | `Goal: Find copper ore` | Caves and ore. Reddish dots show in the shaft near the village | 6 ore held |
| 5:30 | `Goal: Make a copper sword` | Smelting: 6 ore, 2 bars | Sword held |
| 6:00 | `Goal: Make 4 torches` | Night comes: 1 coal and 1 stalk. If there is no coal, the guide gives 4 | Torches held |
| 7:00 | `Goal: Sleep at the inn` | Night, safety, beds. The first night is free | Dawn |
| 9:00 | `Goal: Find Root fort` | Following the arrow to the stump | Fort found |

- **Every step can be done early or skipped.** A step is finished if its result already exists: an old hand who makes
  a sword
  first jumps ahead. Talking to the guide twice ends the lessons for that player.
- **Prompts:** the first time a step comes up, the button for it shows in the box's corner, for keyboard or controller.
- **Late joiners** get the same lessons, unless they have already played another world.
- **Needs:** ticket 142 for torches; bench and furnace that can be placed (today neither can, BALANCE §3); copper
  within 40
  tiles of the start village. The world generator doesn't promise this today: add one fixed vein of 12 ore by the shaft.

### Opening lines
The guide of the first village speaks. There is no opening film: the game starts with you standing there.
```say
Guide: Oh! You fell asleep on the | road again. Long journey?
Guide: Welcome to {town}. | We're low on helping hands.
Guide: Feel that chill? The world | is losing its warmth.
Guide: Bowser sits on the fire at | the bottom of the world.
Guide: Seven keys lock him in. His | crew has every one of them.
Guide: First things first. You | can't fight with bare hands.
Guide: Dig 8 stone and 4 dirt. | We'll build you a bench.
```
```say
Guide: Good hands! Now open your | bag and make a bench.
Guide: Put it down somewhere flat. | A bench needs room.
Guide: Next, a furnace. 20 stone, | and a good hot fire.
Guide: Stuck in a hole? Put blocks | under you as you jump.
Guide: See the reddish dots? | That's copper. Bring some.
Guide: Three ore make one bar. | Two bars make a sword.
Guide: Now you look like trouble. | The good kind.
Guide: Sun's going down. Carry a | torch or carry regrets.
Guide: No coal? Take these four. | Pay me back in stories.
Guide: The inn has a free bed for | you. Only tonight, mind.
```
Morning:
```say
Guide: You slept! Things look | smaller in the morning.
Guide: There's a hollow stump, | {n} steps to the {way}.
Guide: Something big moved in | below it. The roots shake.
Guide: It has the first key. Pack | food. Mind the stomping.
```

## 4. Finding the strongholds
Three layers, so nobody gets lost and explorers can still find things early.

1. **The guide** in any village always knows the lowest stronghold not yet beaten: name, way, distance, depth.
2. **Landmarks** (BIOME_SHEETS §5) show more, and only to players who look:
   - **Watchtower:** its spyglass marks the nearest stronghold not yet found, any number.
   - **Miner's diary** (miner's camp): marks the nearest pocket biome and gives a hint about what lives there.
   - **Broken throne** (castle ruins): its plaque names all seven strongholds and marks the ones for 6 and 7.
3. **Signs on the spot:** the stump over stronghold 1, a beanstalk under the Cloud tower, two lanterns at every apron.

A marked stronghold can be picked as a goal. Marks are `found` in the story state, shared by the world **[Fact]**. No gate
stops anyone from trying number 5 first.

**The guide, for any stronghold:**
```say
Guide: Next is {fort}. | {n} {way}, {deep}.
```
**And one hint for each:**
```say
Guide: Spore keep bounces. So does | Iggy. He's proud of a floor.
Guide: Sunken fort. Turn the | valves and watch the water.
Guide: Cloud tower. Wait, count, | jump. Don't look down.
Guide: Haunted manor. Half the | doors there are liars.
Guide: The old fortress has teeth | in the ceiling. Look up.
Guide: Magma citadel. Know your | way out before you go in.
Guide: That's all seven! Look for | a pipe with a keyhole.
```
**Landmark text:**
```say
Spyglass: Far off, a dark tower. | {fort}, to the {way}.
Diary: Day 9. Found glowing caps. | They throw rocks back at me.
Diary: Day 12. The walls down here | are wet. I can hear bells.
Diary: Day 15. A door I opened | opened me back. Leaving.
Diary: Day 20. So hot my lunch | cooked itself. No complaint.
Plaque: ROOT SPORE TIDE SKY | LANTERN STONE EMBER
Plaque: Seven doors for one fire. | Whoever holds all, holds it.
```

## 5. Strongholds and bosses
**On entering a stronghold** a banner shows its name for 180 frames, as for villages **[Fact]**. **Before a fight**
the boss
has one page and **after it** one page. These show as banners at the top, not boxes, so nobody is stopped while in
danger. In this table `/` divides the two lines.

| Boss | Before | After |
|---|---|---|
| Bramblebrow | `ME BIG. YOU SMALL. / ME DO THE MATH.` | `YOUR HALF LOST IT! / NO, YOUR HALF!` |
| Iggy | `Stand on my floor. / Notice anything? Hee hee!` | `The floor was meant / to tilt YOUR way!` |
| Morton | `I have a long speech. / First I will land on you.` | `As I was saying, / ow, and also, ow.` |
| Lemmy | `Pick a Lemmy, any Lemmy! / Two of us are lying.` | `You guessed! / Again! Again! No?` |
| Ludwig | `In three movements: / fire, spin and silence.` | `The critics / are always so rough.` |
| Roy | `Room's too big for you. / Let me fix that.` | `Fine. You hit like / a wall. Respect.` |
| Wendy | `Mind the floor, dear. / It just did its nails.` | `I'm fine! I meant / to do that! Hmph!` |
| Larry | `Nobody crosses my bridge! / I counted. Nobody. Ever.` | `Okay. One. / One person crossed.` |
| Bowser | `You dug all this way / to lose? I'm touched.` | See §9 |

**Key banner,** for every player in the world, wherever they are:
```banner
{fort} has fallen! | {k} keys to go. (After the seventh: A pipe rose by the first village.)
Root key: things grow again.
Spore key: comfort returns.
Tide key: the springs run.
Sky key: the wind is back.
Lantern key: kinder nights.
Stone key: walls stand firm.
Ember key: the hearths burn.
```

## 6. The villages react
**When:** for 3 in-game days after a key, the first talk with each villager uses the line for that key. After that they
return to their own lines. Every villager of every village knows, because the gift reached them too.

**How a line is chosen:** story line for the key and the villager's first trait, else for the key and role, else the key's
common line. Lines are only text, so machines may differ in who has read what: "read" marks are kept per player.

### Common lines
```say
Any, key 1: My beans came up! All of | them! Overnight!
Any, key 2: The inn smells of bread. | I'd forgotten that smell.
Any, key 3: The well is full again. | I drank until I sloshed.
Any, key 4: Feel that wind? My hat's | in the next village.
Any, key 5: I walked home in the dark | and nothing ate me!
Any, key 6: I leaned on my wall today. | It leaned back.
Any, key 7: The hearth lit itself. | It's time, isn't it?
```

### By personality
One line per trait at three points: after key 1, key 4 and key 7.
```say
Brave, 1: You left without me? | Next time, knock!
Brave, 4: Four keys. I sharpened my | spoon. I'm ready.
Brave, 7: If that castle bites, | bite it back.
Timid, 1: It was huge, wasn't it? | Don't tell me. Tell me.
Timid, 4: I hid a second bed under | my bed. Just in case.
Timid, 7: I'm scared for you. | That's new. Usually it's me.
Cheerful, 1: You did it! I made up a | song! It's mostly your name.
Cheerful, 4: The wind sings along now! | It's flat, but so am I.
Cheerful, 7: Seven! That's all of my | fingers, nearly!
Gruff, 1: Hm. Not bad. | Don't get used to that.
Gruff, 4: Still alive. Good. | Saves me a funeral.
Gruff, 7: Come back in one piece. | That's an order.
Greedy, 1: A key? What would one | fetch, roughly?
Greedy, 4: Trade is up. Danger sells. | Do be careful, though.
Greedy, 7: For you, no charge today. | Don't make me repeat it.
Generous, 1: You look thin. Take these | berries. All of them.
Generous, 4: I baked for the whole | street. And for you, twice.
Generous, 7: Whatever's in my house | is yours. Just come home.
Curious, 1: Was it stuffed with small | ones? I have a theory.
Curious, 4: Is a cloud wet inside? | Did you lick it? Did you?
Curious, 7: A fire that warms a world. | Please take notes for me.
Lazy, 1: Heard you won. I'd clap, | but I just sat down.
Lazy, 4: So much wind. The leaves | rake themselves. Bliss.
Lazy, 7: I'd come along, but it's | downhill. And then uphill.
Hard-working, 1: One done. Good. Six more | and then we rest.
Hard-working, 4: More than half. I fixed | nine roofs meanwhile.
Hard-working, 7: Finish the job. I'll keep | supper warm.
Night owl, 1: I saw the roots glow at | midnight. You missed it.
Night owl, 4: The stars moved closer. | I waved. One waved back.
Night owl, 7: I'll sit up for you. | I'd be up anyway.
```

### By closeness
Added as a second page for friends and above:
```say
Friend: Take this for the road. | No, I insist. Go on.
Close friend: When the bell rings, I | stand next to you.
Best friend: If you ever build a town, | save me the noisy corner.
Lost friend: I miss {name}. | I still set the table.
```

## 7. Raids get harder
Numbers and enemy types: BALANCE §5.2, BIOME_SHEETS (Kingdom) and BOSSES §11.6. Nights stay at 1 in 5 **[Fact]**. The
story
marks four steps:

| Keys | What people see | Guide, on the day after the step |
|---|---|---|
| 0-1 | A loose band | — |
| 2-3 | A captain with a banner | Line 1 |
| 4-5 | A horn that calls more; Bob-ombs | Line 2 |
| 6-7 | Chucks that break through walls | Line 3 |

```say
Guide: They carry a banner now. | Drop the one who holds it.
Guide: Hear a horn, stop the horn. | More come each time.
Guide: They run through walls now. | Build two, or build thick.
```
At dusk of a raid night, a banner for players near the village. At dawn, one of three:
```banner
Raid tonight! | {town} rings the bell.
{town} stands! | Nobody was lost.
{town} stands. | Not everyone does.
{town} was overrun. | Doors stay shut today.
```
- **A villager's death** is named once, to players near the village: `{name} is gone.` No music trick, no blame.
- **After the ending** raids go on, 1 night in 10, without a captain: leftovers with nowhere to go.

## 8. The gate and the castle
**The way down.** The castle lies straight below the first village (STRONGHOLDS §3.1). With the seventh key, a travel
pipe rises beside that village and leads to the castle's apron. Before that, players can dig down and look at the gate.

1. The gate has seven keyholes. It glows for each key the world holds. With fewer than seven:
```say
Gate: Seven locks, {k} still dark. | Behind it, something snores.
```
2. With seven: a 5-second countdown, the locks turn one after another, and the drawbridge falls with Larry on it.
3. Larry's fight (BOSSES §9). When he is beaten, the castle stays open for good and everyone in the world sees:
```banner
The great gate is open! | Bowser stopped snoring.
```
4. Inside, room 10 ("Seven doors") lights one torch per stronghold, with one line each:
```say
Torch: Root. It pushes up through | anything, given time.
Torch: Spore. It lands anywhere and | makes a home of it.
Torch: Tide. It goes out. | It comes back.
Torch: Sky. Nobody owns it. | Many have tried.
Torch: Lantern. Small light, | long night, good trade.
Torch: Stone. It remembers | everyone who built it.
Torch: Ember. Share it, and you | have more, not less.
```
5. In the last lantern room, the closest villager friend of each player is waiting. If they have none, the guide is there:
```say
Friend: Did you think we'd let you | do this part alone?
Friend: I've got food and a good | arm. You do the jumping.
Guide: No friends came? I did. | So that's one.
```

## 9. Bowser and the ending
**Before the fight:** his line in §5. **Between phases,** the friend throws food (BOSSES §10), with one
of these as a banner:
```banner
{name}: Catch!
{name}: | Eat! Then hit him!
{name}: | Last one! Make it count!
```

**The ending.** It plays only for players in the arena, in five steps of about 40 seconds in total. Each player can
hold "A"
to skip their own.

1. **The car sputters away** over the edge of the roof. Bowser's last banner:
```banner
Fine! Keep your warm rock! | It gave me a headache!
```
2. **The roof opens.** Orange light rises from the Underhearth. Everyone stands in it; HP fills.
3. **The view climbs** through the world in five still pictures, 180 frames each, with a gift returning in each: lava
  glow,
   ghost cellar lamps lit, flooded maze in sunlight, roots in leaf, the first village at dawn.
4. **The first village.** The players stand in the street. All living residents have come, and the closest friend
speaks first:
```say
Friend: You're back! You smell of | smoke and very good news.
Guide: The fire belongs to nobody | now. So, to everybody.
Guide: You came to us with empty | hands. Look at them now.
Guide: So. What will you build | tomorrow?
```
   Gruff friends open with this instead:
```say
Friend: Took you long enough. | Soup's hot. Sit down.
```
   If residents died on the way, one page before the last:
```say
Guide: We set a place for those | who couldn't stay. Sit too.
```
5. **Credits** roll as signs over the living village while players can already walk about: the players' names, the
names of
   everyone who lives there, and the number of days it took. No stock text or picture is used.

Everyone else in the world sees one banner:
```banner
The Underhearth burns free! | Come to the first village.
```

**Losing** needs no scene. Bowser, after a wipe:
```banner
Leaving so soon? | I'd just warmed up.
```

## 10. Afterwards
- **The world goes on.** Goal line: `Goal: Live well.` Nothing is taken away.
- **The trowel** (BALANCE §6) turns players into builders; towns, blueprints and jobs become the main game.
- **The castle can be visited.** Bowser returns every 7 in-game days for a rematch.
- **Rematches** in the seven strongholds: at the vault, choose to fight again for materials. Keys and rewards don't
  repeat.
- **Villagers** get new lines after the ending:
```say
Any: My feet were warm this | morning. First time ever.
Brave: So who's next? | Nobody? Shame.
Timid: I slept. A whole night. | With the lamp off!
Greedy: I'm naming a price list | after you. Prices are up.
Lazy: World's saved. | Nap's back on, then.
```
- **The defeated crew,** a small joke that repeats: in each cleared vault, once per visit, a note on the wall:
```say
Note: Gone home. The floor there | stays flat. Mostly. Iggy
Note: To whom it concerns, and | it concerns everyone. Morton
Note: Moved to a warmer place. | Don't write. Wendy
```

## 11. Personality in everyday lines
Today there are 4 greetings per role **[Fact]**. Add two per trait; role lines stay as the second choice.
```say
Brave: Seen any trouble? | Point me at it.
Brave: That scar? A Goomba. | A very sharp one.
Timid: Oh! It's only you. | It is you, right?
Timid: Did the bush just move? | It moved. I'm going in.
Cheerful: Best day ever! | Yesterday was too!
Cheerful: I named a cloud after you! | It rained on Tuesday.
Gruff: What. | Hm. Morning.
Gruff: You're standing in | my sun.
Greedy: Everything has a price. | Hello is free. Today.
Greedy: Is that ore in your bag? | I'm only asking.
Generous: Have you eaten? | Eat again anyway.
Generous: I made too many socks. | Hold out your arms.
Curious: What's under the stone | under the stone? Well?
Curious: I counted the stairs. | There's one too many.
Lazy: I'll wave tomorrow. | Consider yourself waved.
Lazy: Work's in the morning. | Which one, I didn't say.
Hard-working: Talk while I hammer. | I can do both.
Hard-working: Hands idle? | I have a list.
Night owl: Is it morning? | How awful.
Night owl: The moon's my favourite | shopkeeper. Always open.
```
**When you attacked the village:**
```say
Any: That hurt. | Don't do it again.
Any: Get out of {town}! | We saw what you did!
Any: You paid. Fine. | We're watching you.
```

## 12. Story scenes online
The rule: **the story never stops anyone who isn't looking at it.**

| Kind | Who sees it | World | Example |
|---|---|---|---|
| **Box** | Only the player who talks | Runs on. That player stands still and can be hurt: any hit closes the box | Guide, villagers |
| **Banner** | One zone or the whole world, 180 frames | Runs on. Nobody stops | Keys, raids, boss lines |
| **Scene** | Players in the arena | Runs on outside. Those inside can't be hurt | Ending |

- **State or picture:** anything that changes the world (key, gate, reward, lesson done) happens on one frame in
  `g_ow`. Text
  only shows it. Skipping, lag or a different language can't change the result.
- **Shared, once:** `found`, `beaten`, `gate_open`, `bowser_beaten`. The first two exist **[Fact]**; the others are new.
- **Per player:** lesson step (4 bits), chosen goal (4 bits), rewards taken (9 bits), key lines heard (7 bits). Saved
  with the
  character's place in the world, in `g_ow`, because input decides them.
- **Two players at one villager** each have their own box and page **[Fact]**.
- **Banners queue,** at most 4. A new raid or key banner goes to the front. A story banner is dropped when it is more
  than 20
  seconds late.
- **Joining later:** the guide sums it up in two pages, and the lessons are offered.
```say
Guide: You're new! The others have | {k} keys left to find.
Guide: Here, your share of the | rewards. Go and catch up!
```
- **Ending:** players outside aren't pulled in. They can walk up to the feast at the first village, which lasts until
  dusk.

## 13. Tickets this gives
| Work | Needs |
|---|---|
| T1 Line table with speaker, step, trait and pages; tokens; length test | 113 |
| T2 Goal line, arrow, choosing a goal | T1, 080 |
| T3 Start beside a village, 3 berries: done (538d921). No fixed copper vein: over 200 worlds the nearest copper beside the start is 17 rows down (median; 90% within 26, worst 47), and the nearest shaft is 188 columns away (median; worst 728) | — |
| T4 Lessons (§3) with prompts | T1-T3, 142, placeable bench and furnace |
| T5 Banner queue; key and raid banners | 138 |
| T6 Village gifts per key (§1) | 080, raids, farming |
| T7 Trait lines (§6, §11) | R1, R2 |
| T8 Daily requests (§2) | R1, R2 |
| T9 Gate, castle lines, ending, credits | 089, 084b |
