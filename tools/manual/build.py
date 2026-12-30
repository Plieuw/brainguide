#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Write build/manual.html from the firmware's own tables and screens.

    make manual        also prints docs/manual.pdf, with Chromium
"""
import base64, json, math, struct, zlib
from pathlib import Path

B = Path(__file__).resolve().parents[2] / "build"
M = json.loads((B / "manual.json").read_text())["models"]
RAW = (B / "manual.raw").read_bytes()
SCALE = 4


def png(n):
    """Screen n as a one-bit picture, white on black."""
    f = RAW[n * 1024:(n + 1) * 1024]
    rows = b""
    for y in range(64):
        bits = "".join(str(f[(y >> 3) * 128 + x] >> (y & 7) & 1) * SCALE for x in range(128))
        rows += (b"\0" + int(bits, 2).to_bytes(len(bits) // 8, "big")) * SCALE
    def part(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    d = (b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", 128 * SCALE, 64 * SCALE, 1, 0, 0, 0, 0))
         + part(b"IDAT", zlib.compress(rows, 9)) + part(b"IEND", b""))
    return "data:image/png;base64," + base64.b64encode(d).decode()


def screen(n, alt, cls=""):
    return f'<img class="screen {cls}" src="{png(n)}" alt="{alt}">'


# What each engine amount does when it goes down and up, two ways to say it.
# Playful, but each line must stay true to what the sound does.
WIND = [(("round as a pebble", "smooth as butter"), ("grows teeth", "shows its claws")),
        (("dusk falls", "pulls the curtains"), ("the sun comes up", "turns on all the lamps")),
        (("holds its breath", "not a puff of air"), ("huffs and puffs", "lets the wind in")),
        (("hollow, inside out", "sings backwards into a jar"), ("sings into a drainpipe", "hollow as an old tree")),
        (("nibbled at the edge", "tickled on its toes"), ("stroked in the middle", "scratched on its tummy")),
        (("forgets at once", "gone in a blink"), ("remembers for ages", "won’t stop humming")),
        (("floppy as a noodle", "bends like grass"), ("stiff as a fence", "stands up very straight")),
        (("shrinks to a thimble", "moves into a matchbox"), ("grows a big belly", "moves into a barn")),
        (("opens wide", "yawns"), ("pinches its nose", "talks through a straw")),
        (("argues with its neighbours", "swaps left and right"), ("holds hands with everyone", "sings with the whole family")),
        (("minds its manners", "sits very still"), ("buzzes like a wasp", "a bee in its hat")),
        (("jumps right up", "out of bed at once"), ("wakes up slowly", "five more minutes")),
        (("marches in step", "sees one of everything"), ("sees double", "wobbles arm in arm")),
        (("a grumpy uncle hums below", "a bear hums along"), ("a cousin hums on top", "a mosquito hums along")),
        (("rocks like a boat", "sways in a hammock"), ("flutters its tongue", "purrs like a cat")),
        (("tiptoes in", "enters on socks"), ("slams the door", "says BOO first"))]
SOLID = [(("keeps a straight face", "stands its ground"), ("droops after every whack", "goes boing")),
         WIND[5],
         (("wears a woolly hat", "under a blanket"), ("glitters all over", "covered in tinsel")),
         (("hit with a mitten", "hit with a pillow"), ("hit with a spoon", "hit with a pebble")),
         (("poked in the tummy", "right in the middle"), ("tapped on the rim", "tapped on its elbow")),
         (("soft shoes", "no footsteps"), ("tap shoes", "clicks its heels")),
         (("empties its pockets", "nothing rattles"), ("pockets full of pebbles", "a drawer full of forks")),
         (("lives in a matchbox", "lives in a teacup"), ("lives in a barn", "lives in a whale")),
         (("stays outdoors", "leaves its house at home"), ("its house sings along", "the walls join in")),
         (("", ""), ("can’t sit still", "drums its fingers")),
         WIND[6],
         (("travels light", "skipped breakfast"), ("ate too much porridge", "a very full tummy")),
         (("whispers up close", "keeps the windows shut"), ("opens all the windows", "a head full of air"))]
BOWL = {13: (("huddles together", ""), ("stretches in all directions", ""))}

# what it sounds a bit like, and what it is like
# What core/critter.c makes each of them do, for the ear.
LISTEN = [
    "the lashes beating, and a shy little shrink when you touch it", "a squeeze that travels from nose to tail", "every pulse of the bell", "arms swaying, after a moment of hiding",
    "a shimmer along the glass ribs", "bubbles going up, one straw at a time", "its mouth opening and closing", "tails, wriggling, and then a little rest", "teeth turning, right after the bite", "vowels wandering about, and a tremble",
    "the frond uncurling after every pluck", "a spark racing down the tail", "another ring being added", "it reaching down and bumping into things", "a note walking in at the bright end and out at the dark one",
    "a rustle, then a flutter", "wings", "it changing its mind about its shape", "one becoming two becoming one", "little messages in the threads",
    "lub, and then dub. Play faster and its heart races", "ribs rattling one after the other", "a shell in no hurry at all", "the snap, and then it slowly opening again", "seeds leaving in gusts", "spores drifting down",
    "petals opening after the knock", "the slow beat of its wings", "six small feet running off", "it winding itself up"]
# The four whose FM jack drives a synced oscillator, syncs[] in core/wind.c.
PLUG = {0: "It screams", 1: "It gargles", 13: "Something talks back", 16: "The wings sing"}
# One of each pair that looked alike, `cross` and crosses[] in core/wind.c.
ARGUES = (2, 7, 8, 12, 15, 18, 22)
ABOUT = [
    ("a trumpet", "Lives in ponds and thinks it is a brass band. Wiggles its eyelashes when you blow."),
    ("a trombone", "Late for everything. Stretches, thinks about it, then the rest of it arrives."),
    ("a flugelhorn", "Has never been in a hurry. Soft all over, even when it shouts."),
    ("a tuba", "Sat on this rock a hundred years ago and has been comfortable since."),
    ("a recorder", "Lives in a tiny glass box with one slit in it. Very tidy. Whistles through the gap."),
    ("a pan flute", "A row of straws with bubbles going up. Always thirsty."),
    ("a clarinet", "A slipper that lost its foot. Swims like a corkscrew, bumps, backs up, tries again."),
    ("a flute", "Forty of them in one heap. Say boo and they are gone. Will be frogs."),
    ("a kazoo with ambitions", "All mouth, all teeth. Would like a hug. Do not hug it."),
    ("a ghost doing choir practice", "You have a pair of these in your neck. These two have learned to sing without you."),
    ("a guitar", "Shy. Rolled up most of the time. Pluck it and it peeks out."),
    ("a violin", "Has a thought. Sends it down its tail. Has another one."),
    ("a cello", "Remembers every winter it ever had, and would like to tell you about them. Slowly."),
    ("a double bass", "Nobody has seen the top half. The bottom half is looking for something."),
    ("a sitar", "A snail that moved into your ear and hung up strings. They all join in."),
    ("a mandolin", "Fell off a bird and started a career. Everything it says, it says twice."),
    ("a viola", "Four big eyes, all painted on. Dusty, husky, up all night."),
    ("a boom from the cellar", "Has no shape and is fine with that. Oozes towards the nearest speaker."),
    ("a singing bowl", "Can’t decide, so it becomes two. Then the two of them wobble."),
    ("a harp on the moon", "The gossip network under the forest. Everybody knows everything down there."),
    ("a kick drum", "Falls in love four times a bar."),
    ("a snare drum", "Forgot its skin somewhere. Rattles when it laughs."),
    ("a tom", "Has been carrying its drum around for eighty years. Knock first."),
    ("a tabla", "All fingers and very quick. Smells of dinner. The fly has been told, several times."),
    ("a crash cymbal", "One good whack and all its children leave home."),
    ("a ride cymbal", "A pointy hat with nobody under it. Stands in wet grass with its cousins and drops glitter when it is happy."),
    ("a gong", "Takes a deep breath, opens slowly, and then there is no stopping it."),
    ("thunder in a kitchen", "A flying tablecloth. Flap it and the weather changes."),
    ("an anvil", "Dressed for battle since Tuesday. Opens its coat when you knock."),
    ("a spring from an old sofa", "Hugs things. Winds itself up. Goes sproing."),
]
# What lives in the feedback of each, gills[] in core/wind.c. Which way it goes is in the table there.
GILL = {0: "a funnel that opens wide when it shouts", 1: "a lump that crawls from nose to tail and rubs out colours on its way", 2: "water. Everything wobbles a little",
        3: "a curtain, slowly opening and closing", 4: "a glass pipe that only likes the high bits", 5: "drops that fall up, and then the same drops again", 6: "the groove to its mouth. Open is bright, shut is dark",
        7: "a tail, going swish swish swish", 20: "a second heart, a moment later", 21: "a comb made of ribs", 22: "a hollow shell with somebody humming in it", 23: "a trap. Hit it hard, and it shuts on the sound",
        28: "a lid that keeps the rumble out", 29: "a spring that sends everything back, sproing"}
PANEL = ["HARMONICS", "TIMBRE", "MORPH", "FM"]
PAIRS = [(0, 1), (0, 2), (0, 3), (1, 2), (1, 3), (2, 3)]
BANKS = [("The Puffers", "give them breath", "wind"), ("The Twangers", "pluck, bow or bonk", "string"), ("The Bonkers", "please hit them", "solid")]


def words(m, k, end):
    table = WIND if m < 20 else SOLID
    out = []
    for t, low, high in sorted(M[m]["knobs"][k]["to"], key=lambda r: -abs(r[1 + end])):
        v = (low, high)[end]
        if abs(v) < 20 or (low > 0) == (high > 0) and low and high and abs(v) <= abs((low, high)[1 - end]) and end == (abs(low) >= abs(high)):
            continue                      # nothing much, or the same thing at both ends
        w = ((BOWL.get(t) if m == 18 else None) or table[t])[v > 0]
        w = w[(m + k) % 2] or w[0]
        if w:
            out.append(w)
    if k == 2 and abs(M[m]["climb"][end]) >= 30:
        out.append("echoes climb the stairs" if M[m]["climb"][end] > 0 else "echoes fall down a well")
    return out[:2] or ["gets lost in its own echo"]


def dial(turn=0, name="", size=46, both=False):
    """turn: -1 to 1, or None for an arc with both ends."""
    def at(v, r):
        a = math.radians(v * 140 - 90)
        return f"{50 + r * math.cos(a):.1f} {50 + r * math.sin(a):.1f}"
    s = f'<svg class="dial" width="{size}" height="{size}" viewBox="0 0 100 100" aria-hidden="true">'
    s += f'<path d="M{at(-1, 46)}A46 46 0 1 1 {at(1, 46)}" fill="none" stroke="currentColor" stroke-width="2.5" stroke-dasharray="1 6" stroke-linecap="round"/>'
    s += '<circle cx="50" cy="50" r="31" fill="none" stroke="currentColor" stroke-width="5"/>'
    s += f'<path d="M{at(turn, 8)}L{at(turn, 28)}" stroke="currentColor" stroke-width="7" stroke-linecap="round"/>'
    if both:
        s += f'<path d="M{at(-1, 38)}L{at(-1, 48)}M{at(1, 38)}L{at(1, 48)}" stroke="currentColor" stroke-width="5" stroke-linecap="round"/>'
    return s + "</svg>"


def wave(kind):
    p = {"Env": "M2 26L8 4C14 20 26 24 58 25", "LFO": "M2 15C9 -2 16 -2 23 15S37 32 44 15 54 4 58 6",
         "Drift": "M2 18C8 12 12 20 18 14S26 4 33 9 41 22 47 20 54 10 58 13",
         "Dice": "M2 20H14V8H26V24H38V13H50V5H58",
         "Noise": "M2 15L5 6 8 22 11 10 14 26 17 5 20 19 23 9 26 24 29 12 32 27 35 7 38 18 41 4 44 23 47 11 50 25 53 8 58 16",
         "Ring mod": "M2 15C4 8 6 8 8 15S12 26 15 15 20 0 23 15 27 30 30 15 34 0 37 15 42 26 45 15 50 8 52 15 56 19 58 15",
         "Shift": "M2 24C8 14 14 14 20 24M14 18C20 8 26 8 32 18M28 12C34 2 40 2 46 12M50 14L56 4M56 4L50 5M56 4L57 10",
         "Phase": "M2 15C4 -4 12 0 16 14S28 32 30 15C32 -4 40 0 44 14S56 32 58 15",
         "Osc": "M2 25L16 5V25L30 5V25H36V5H46V25H58"}[kind]
    return f'<svg class="wave" viewBox="0 0 60 30" aria-hidden="true"><path d="{p}" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round"/></svg>'


PETS = {"Env": ("the Hiccup", "Jumps at every note, then sits down again."), "LFO": ("the Swing", "Back and forth, back and forth."),
        "Drift": ("the Daydream", "Wanders off. Comes back. Wanders off."), "Dice": ("the Dice", "Something else every single time."),
        "Noise": ("the Breeze", "Blows sand through the keyhole."), "Ring mod": ("the Bell Goblin", "Turns whatever it touches into bells."),
        "Shift": ("the Twin", "Sings along, somewhere else."), "Phase": ("the Twister", "Ties a knot in the sound."), "Osc": ("the Grumbler", "Growls along. Big teeth right, square teeth left.")}


def where(q12):
    st = 12 * math.log2(q12 / 4096)
    return ("way down below" if st < -11 else "a bit lower" if st < -1 else "next to it" if st < 1 else "a bit higher" if st < 11 else "way up high" if st < 20 else "up on the roof")


def source(kind, a, b):
    if kind in ("Env", "LFO", "Drift", "Dice"):
        slow = kind == "LFO" and (" A slow one." if a < 32 else " Quick, but it needs a moment." if b else "")
        return PETS[kind][1] + (slow or "")
    if kind == "Noise":
        return "Right: fine sand. Left: gravel."
    if kind == "Osc":
        return f"Right: big teeth, {where(a)}. Left: square teeth, {where(b)}."
    return f"Right: {where(a)}. Left: {where(b)}." if where(a) != where(b) else f"{where(a).capitalize()}, both ways, but not the same."


def friends(a, b):
    """Two knobs holding hands."""
    return ('<svg class="friends" viewBox="0 0 70 34" aria-hidden="true"><g fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round">'
            '<circle cx="14" cy="14" r="10"/><circle cx="56" cy="14" r="10"/><path d="M23 19C30 31 40 31 47 19"/><path d="M8 24L5 31M19 24L20 31M51 24L50 31M62 24L65 31"/><path d="M10 17Q14 21 18 17M52 17Q56 21 60 17"/></g>'
            '<g fill="currentColor"><circle cx="11" cy="11" r="1.6"/><circle cx="17" cy="11" r="1.6"/><circle cx="53" cy="11" r="1.6"/><circle cx="59" cy="11" r="1.6"/></g></svg>'
            f'<b>{a} + {b}</b>')


def page(body, cls="", no=None):
    foot = f'<div class="foot">{no}</div>' if no else ""
    return f'<section class="page {cls}">{body}{foot}</section>'


FIRST = 12           # page of the first model
out = []

# cover
cells = "".join(screen(m * 9, "") for m in range(30))
out.append(page(f'<div class="covergrid">{cells}</div><h1>BrainGuide</h1><p class="sub">A field guide to thirty small noisy creatures and how to tickle them</p><p class="by">by Plieuwski</p>', "cover"))

# everyone
b = '<h2>Everybody who lives here</h2><p>There are three families. BANK takes you to the next family. MODEL takes you to the next door.</p>'
for i, (n, sub, cls) in enumerate(BANKS):
    b += f'<h3 class="{cls}">{n} <em>{sub}</em></h3><div class="ten {cls}">'
    for m in range(i * 10, i * 10 + 10):
        b += f'<a href="#m{m}">{screen(m * 9, M[m]["name"])}<b>{M[m]["name"]}</b></a>'
    b += "</div>"
out.append(page(b, "", 2))


def ctl(k, role, text):
    return f'<div class="ctl">{dial(0, both=True, size=64)}<em>{role}</em><b>{k}</b><span>{text}</span></div>'


# the film
r = 30 * 9
b = '<h2>First, there is a film</h2><p>Switch it on and please sit down. It takes eighteen seconds and it is about how this thing got its name.</p><div class="film">' + "".join(f'<figure>{screen(r + 6 + i, t)}<figcaption><b>{t}</b>{u}</figcaption></figure>' for i, (t, u) in enumerate([
    ("A brain", "made of gnats. It swims off, trailing its nerves. Nobody planned that."), ("Ten ants", "carry in the name. It is heavier than they thought."), ("Hup!", "They throw. They are very strong and a bit careless."),
    ("Everybody", "comes to look. Some of them turn round once, to show their other side."), ("Letters", "can fly too, if they have had enough."), ("One ant", "was told to bring the exclamation mark.")])) + '</div><p>In a hurry? Touch any button. Then you are back with <b>the one you played with last time</b>, in the same room. It takes a moment to remember, so do not pull the plug mid-tickle.</p>'
out.append(page(b, "", 3))

# knobs
b = '<h2>Four knobs to tickle them with</h2><p>Straight up means: leave it alone, it is happy. Every other direction means trouble, and trouble is the good part.</p><div class="four two">' + ctl("HARMONICS", "Its body", "Bigger, smaller, bendier. What it is made of.") + ctl("TIMBRE", "Your touch", "Where you poke it, and with what.") + ctl("MORPH", "Its sense of time", "Gone in a blink, or humming until supper.") + ctl("FM", "Its temper", "How close it is to biting.") + '''</div>
<p>On its own page every creature gives these four knobs its own names. They show up on the screen when you turn them.</p>
<table class="plain"><tr><th>FREQ</th><td>How high it sings. The only knob for that. All the others promise to keep their paws off.</td></tr>
<tr><th>LEVEL</th><td>How much you mean it.</td></tr>
<tr><th>Both buttons</th><td>Poke it once.</td></tr>
<tr><th>Two outputs</th><td>One for your left ear, one for your right. It likes to be in the middle.</td></tr></table>'''
out.append(page(b, "", 4))

# waking
b = '<h2>How to wake one up</h2><p>Send it a trigger. A small one is a pat on the head. A tall one is a surprise party.</p><div class="wake">' + "".join(f'<div>{screen(r + 3 + i, t)}<p><b>{t}</b>{u}</p></div>' for i, (t, u) in enumerate([("Asleep", "Do not be fooled. It can hear you."), ("Awake", "You are playing nicely. It hums along and thinks well of you."), ("Too much!", "You are not playing nicely at all. Keep going.")])) + '''</div>
<p>Push past nice and it doesn’t get much louder. It gets <b>stranger</b>. The Puffers jump up to another note. The bowed ones growl. The plucked ones howl, and so do most of the Bonkers.</p>
<p>With no trigger cable, the Puffers and the bowed ones sing all day. The others wait until the note changes, and then they jump.</p>'''
out.append(page(b, "", 5))

# walks
b = '<h2>They do not sit still for you</h2><p>Whoever has fins, legs or a bell goes for walks. Out on one side, in again on the other, at a slant when they feel artistic. Play louder and they hurry.</p><div class="film">' + "".join(f'<figure>{screen(r + 12 + i, t)}<figcaption><b>{t}</b>{u}</figcaption></figure>' for i, (t, u) in enumerate([
    ("Jellyfish", "goes up. Then it is at the bottom again. It has no idea how."), ("Manta", "turns round now and then. Yes, it has a side too."), ("Beetle", "is on its way to something important."),
    ("Earthworm", "left some time ago. The rest of it is still here."), ("Anemone", "stays. One foot on the rock and it is not letting go."), ("Toadstool", "stays as well. It dances from the ankles up.")])) + '</div><p>Whoever grows on something keeps its foot on the floor. Wave LEVEL about and only the top gets excited. And see: nobody is flat.</p>'
out.append(page(b, "", 6))

# visitors
b = '<h2>Sometimes there is a visitor</h2><p>Once in a couple of minutes a neighbour drops by, walks round for a good look, and leaves. Only ever one, and only somebody who really lives there.</p><div class="film guests">' + "".join(f'<figure>{screen(r + 26 + i, t)}<figcaption><b>{t}</b>{u}</figcaption></figure>' for i, (t, u) in enumerate([
    ("A volvox", "rolls past Stentor with its children inside."), ("The stirrup", "is the smallest bone you have. It knocks at Cochlea’s door."), ("A fly", "visits Flytrap. We did warn it."), ("A snail", "came for the toadstools and brought its house."),
    ("A grain of pollen", "flies into the throat. Sorry about the sneeze."), ("A woodlouse", "has fourteen feet and all of them say hello to Earthworm."), ("A grasshopper", "lands on Dandelion’s lawn."), ("A dung beetle", "shows Beetle what it made today.")])) + '</div><p>Everybody wears newspaper grey: tiny dots, with the light coming from the top left. Play louder and the light goes up. When it has to think very hard the grey goes first, then the visitors stay away. The song comes before the clothes.</p>'
out.append(page(b, "", 7))

# pets
b = '<h2>Everyone keeps two pets</h2><p>Look for the small TIMBRE and MORPH knobs, the ones that belong to a cable. No cable in? Then a pet lives there. Turn the knob left or right and let it out.</p><div class="srcs">' + "".join(f'<div>{wave(k)}<b>{n[0].upper() + n[1:]}</b><span>{t}</span></div>' for k, (n, t) in PETS.items()) + '</div><p>The first four pull at the knobs themselves. The other five sing along, and then get lost in the echo together with their owner.</p><p>Plug in a cable and the pet goes back in its basket.</p>'
out.append(page(b, "", 8))

# friends
b = '<h2>Knobs have friends</h2><p>One knob makes a creature look different. Two friends turned together make it <b>do</b> something: it starts listening to itself, and it likes what it hears.</p><div class="bigfriends">' + friends("one way", "same way") + '</div><p>Turn friends the same way and they cheer each other on. Turn them opposite ways and they bicker. Both are fun. Every page tells you who is friends with whom.</p><h3>Five small adventures</h3><ol><li>Put all four knobs straight up. Say hello.</li><li>Turn one all the way left. Then all the way right. Say sorry.</li><li>Leave it halfway and go and get its friend.</li><li>Let out a pet.</li><li>Now push LEVEL up and see who is boss.</li></ol><p>Lost? Straight up is always home.</p>'
out.append(page(b, "", 9))

# what lives in the echo
b = '<h2>Something lives in the echo</h2><p>When a creature listens to itself, the sound goes round and round inside. For fourteen of them there is something sitting on that road, and everything has to pass it. Every time.</p><div class="pairs">' + "".join(f'<div>{screen(r + 18 + 2 * i, "")}{screen(r + 19 + 2 * i, "")}<p><b>{t}</b> {u}</p></div>' for i, (t, u) in enumerate([
    ("Paramecium", "has a mouth in the way. Shut is dark, open is bright."), ("Flytrap", "has, well, a trap. Hit it hard and it shuts, and the bright bits are inside."), ("Earthworm", "has a lump that crawls along and rubs out colours."), ("Heart", "has another heart. That one is always a bit late.")])) + '</div><p>With all knobs straight up there is no echo, so nobody is home. Turn something and watch: what you see moving is what you hear.</p><p>Their own pages tell you who has what. The others need all their thoughts for singing.</p>'
out.append(page(b, "", 10))

# lungs
b = '<h2>They all share one pair of lungs</h2><p>Hold MODEL and turn the four knobs. You are now changing the room they sing in, and the room breathes.</p><div class="moods">' + "".join(f'<figure>{screen(r + i, t)}<figcaption><b>{t}</b> {u}</figcaption></figure>' for i, (t, u) in enumerate([("A shoebox.", "Cosy."), ("A church.", "Mind the pigeons."), ("The inside of a mountain.", "Say something once and it stays.")])) + '</div><div class="four">' + ctl("HARMONICS", "How big", "Shoebox to mountain.") + ctl("TIMBRE", "How light", "Cellar to greenhouse.") + ctl("MORPH", "How long", "At the very end it never stops.") + ctl("FM", "How much", "One toe in, or under water.") + '</div><p>Let go of MODEL and the knobs belong to the creature again. A knob you moved picks up where the creature left off, without a fright.</p>'
out.append(page(b, "", 11))

# the creatures
for m, x in enumerate(M):
    cls = BANKS[m // 10][2]
    name = [k["name"] for k in x["knobs"]]
    b = f'<header><div><h2 id="m{m}">{x["name"]}</h2><p>sounds a bit like {ABOUT[m][0]}</p></div><span class="bank">{BANKS[m // 10][0]}, door {m % 10 + 1}</span></header>'
    b += f'<div class="hero">{screen(m * 9, x["name"])}<div><p>{ABOUT[m][1]}</p><p class="listen"><b>Listen for</b> {LISTEN[m]}.</p>' + (f'<p class="listen"><b>Cable in FM?</b> {PLUG[m]}.</p>' if x["synced"] else "") + ('<p class="listen"><b>Argues with itself</b>, more so with FM to the right.</p>' if m in ARGUES else "") + (f'<p class="listen"><b>Folds up</b> when you turn {name[x["fold"][0]]}.</p>' if x["fold"][0] >= 0 else "") + '</div></div>' + (f'<p class="echo"><b>In its echo</b> {GILL[m]}.</p>' if x["gill"] else "")
    for k in range(4):
        l, rr = words(m, k, 0), words(m, k, 1)
        b += f'<div class="knob">{screen(m * 9 + 1 + 2 * k, "")}<p>{"<br>".join(f"<span>{w}</span>" for w in l)}</p><div class="mid">{dial(0, both=True, size=36)}<b>{name[k]}</b><span>{PANEL[k]}</span></div><p class="r">{"<br>".join(f"<span>{w}</span>" for w in rr)}</p>{screen(m * 9 + 2 + 2 * k, "")}</div>'
    b += '<div class="strip"><div><h4>Its pets</h4>'
    for i, n in enumerate(["TIMBRE", "MORPH"]):
        k, a, c = x["sources"][i]
        b += f'<div class="pet">{wave(k)}<p><b>{PETS[k][0][0].upper() + PETS[k][0][1:]}</b> at {n}. {source(k, a, c)}</p></div>'
    b += '</div><div><h4>Best friends</h4><div class="pals">' + "".join(f"<div>{friends(name[PAIRS[i][0]], name[PAIRS[i][1]])}</div>" for i in x["bonds"]) + "</div></div></div>"
    out.append(page(b, "model " + cls + (" gilled" if x["gill"] else ""), FIRST + m))

# small print
b = '''<h2>The very small print</h2><p>For grown-ups, and for people who want to know which hole the cable goes in.</p>
<table class="plain"><tr><th>V/OCT</th><td>One volt is one octave. FREQ goes one octave up or down and stops at notes that get along.</td></tr>
<tr><th>TRIG</th><td>About 5 volts is an ordinary poke. Higher is harder.</td></tr>
<tr><th>LEVEL</th><td>Nice until about 3.6 volts. After that, see “Too much!”</td></tr>
<tr><th>HARMONICS in</th><td>Is added to the knob.</td></tr>
<tr><th>TIMBRE, MORPH, FM in</th><td>Go through the small knobs that belong to them. With a cable in FM, the FM knob looks after the cable. For Stentor, Earthworm, Roots and Moth, turn that knob up: the note stays, and the colours run up and down.</td></tr>
<tr><th>MODEL in</th><td>Moves you a few doors along.</td></tr>
<tr><th>Hold BANK</th><td>Shows how hard it is thinking.</td></tr></table>
<h3>If the screen says</h3><table class="plain"><tr><th>REVERB OFF</th><td>Far too much thinking. It puts its toys away one by one, first its grey coat and last of all the lungs. They come back when things calm down, or with the next creature.</td></tr><tr><th>NO CAL</th><td>It forgot its tuning and is guessing politely.</td></tr><tr><th>NO KNOBS</th><td>It can’t feel you turning. Everything stays straight up.</td></tr><tr><th>ERROR</th><td>It fell over. Take its picture, then switch off and on.</td></tr></table>
<p class="note"><b>These creatures have only just moved out.</b> Their older brothers and sisters live in one real module. When we wrote this down, this litter had only been tried in a computer. The volts are our best guess. Start quietly.</p><p>BrainGuide GUIDE-0.15-96K</p>'''
out.append(page(b, "last", FIRST + 30))

CSS = """
@page{size:148mm 210mm;margin:0}*{box-sizing:border-box}html{-webkit-print-color-adjust:exact;print-color-adjust:exact}
body{margin:0;background:#fff;color:#111;font:11pt/1.42 Caladea,serif;--ink:#111}
.page{width:148mm;height:210mm;padding:12mm 11mm 10mm;position:relative;break-after:page;overflow:hidden}
.wind{--ink:#0b5c8a}.string{--ink:#9a5a00}.solid{--ink:#a3262a}
h1,h2{font-family:Caladea,serif;font-weight:700;letter-spacing:-.01em;margin:0}h2{font-size:25pt;line-height:1.1;margin-bottom:3mm}
h3{font-size:14pt;margin:4.5mm 0 1.8mm}p{margin:0 0 2.6mm}.screen{display:block;width:100%;image-rendering:pixelated;background:#000;border-radius:1mm}
.foot{position:absolute;bottom:6mm;right:11mm;font-size:9pt}
.cover{padding:0;background:#000;color:#fff}.covergrid{display:grid;grid-template-columns:repeat(5,1fr);gap:0;padding:9mm 6mm 0}.covergrid .screen{border-radius:0;padding:.8mm}
.cover h1{font-size:50pt;line-height:1;margin:15mm 11mm 0}.cover .sub{font:18pt/1.3 Caladea,serif;margin:5mm 11mm 0;max-width:112mm}.cover .by{font:italic 18pt/1.3 Caladea,serif;margin:9mm 11mm 0}.cover .ver{position:absolute;bottom:10mm;left:11mm;font-size:8.5pt;margin:0}
.ten{display:grid;grid-template-columns:repeat(5,1fr);gap:2.2mm 2.4mm}.ten a{color:inherit;text-decoration:none;line-height:1.25;font-size:9.5pt}.ten b,.ten span{display:block}.ten b{margin-top:.8mm;font-size:9.5pt}
h3{color:var(--ink)}h3 em{font-weight:400;font-size:11pt}
.four{display:grid;grid-template-columns:repeat(4,1fr);gap:3mm;margin:4mm 0 4.5mm}.ctl{text-align:center;font-size:9.6pt;line-height:1.3}.ctl b,.ctl em,.ctl span{display:block}.ctl em{font:700 13pt/1.25 Caladea,serif;margin-top:1mm}.ctl b{font:600 6.8pt/1.6 Inter,sans-serif}
table.plain{border-collapse:collapse;width:100%;margin:2mm 0 3mm}.plain th{text-align:left;font:600 8pt/1.7 Inter,sans-serif;width:34mm;vertical-align:top;padding:1.5mm 3mm 1.5mm 0}.plain td{padding:1.5mm 0}.plain tr{border-top:.2mm solid #bbb}
.chart{width:100%;display:block;margin:2mm 0 3mm}.side{display:flex;gap:6mm;align-items:center}.side svg{flex:none}ol{margin:0;padding-left:5mm}li{margin-bottom:.8mm}
.srcs{display:grid;grid-template-columns:1fr 1fr;gap:6mm 5mm;margin:5mm 0}.srcs>div{display:grid;grid-template-columns:19mm 1fr;column-gap:3mm;align-items:start}.srcs .wave{grid-row:span 2;width:19mm}.srcs b{font-size:12.5pt;line-height:1.2}.srcs span{font-size:10.4pt;line-height:1.3}
.rooms{display:grid;grid-template-columns:repeat(3,1fr);gap:3mm}figure{margin:0}figcaption{font-size:10.4pt;line-height:1.3;margin-top:1mm}.note{border:.3mm solid #111;border-radius:1.5mm;padding:2.5mm 3mm;margin-top:4mm}
.wake{margin:4mm 0}.wake>div{display:grid;grid-template-columns:72mm 1fr;gap:5mm;align-items:center;margin-bottom:3mm}.wake p{margin:0}.wake b{display:block;font-size:15pt;line-height:1.2}.wake p b+*{display:block}.moods{display:grid;grid-template-columns:repeat(3,1fr);gap:4mm;margin:4mm 0 5mm}figcaption b{display:block}.film{display:grid;grid-template-columns:1fr 1fr;gap:2.6mm 6mm;margin:3mm 0}.film figcaption{line-height:1.25}.guests{gap:2mm 6mm}.guests figure{display:grid;align-content:start}.guests .screen{width:71%}.guests figcaption{font-size:9.6pt;margin-top:.5mm}.echo{border:.4mm dotted var(--ink);border-radius:3mm;padding:.7mm 3mm;margin:-1.6mm 0 3mm;font-size:9.8pt;line-height:1.3;text-align:center}.echo b{color:var(--ink)}.gilled .hero{margin-bottom:3.6mm}.gilled .knob{margin-bottom:2.4mm}.gilled .strip{padding-top:2mm}.last td,.last th{padding:1mm 0!important}.last .plain{margin:1mm 0 2mm}.last h3{margin:3mm 0 1mm}.pairs>div{display:grid;grid-template-columns:44mm 44mm 1fr;gap:3mm;align-items:center;margin-bottom:3.4mm}.pairs{margin:4mm 0}.pairs p{margin:0;font-size:10.4pt;line-height:1.3}.pairs b{display:block;font-size:13pt}
.two{grid-template-columns:1fr 1fr;gap:6mm 8mm;margin:6mm 6mm}
.friends{display:block;width:21mm;margin:0 auto}.bigfriends{text-align:center;margin:3mm 0 5mm}.bigfriends .friends{width:52mm}.bigfriends b{display:none}li{margin-bottom:1.4mm}ol{margin-bottom:4mm;padding-left:6mm}
.model{padding-top:10mm}.model header{display:flex;align-items:flex-end;margin-bottom:4mm}.model h2{margin:0;font-size:32pt;line-height:1;color:var(--ink)}.model header p{margin:1mm 0 0;font-style:italic;font-size:12.5pt;line-height:1.2}.bank{margin-left:auto;font-size:9.5pt;padding-bottom:.4mm;flex:none}
.hero{display:grid;grid-template-columns:84mm 1fr;gap:4.5mm;align-items:center;margin-bottom:4.5mm}.hero p{margin:0;font-size:11.4pt;line-height:1.36}.hero .listen{margin-top:1.3mm;font-size:9.8pt;line-height:1.3}
.knob{display:grid;grid-template-columns:29mm 1fr 20mm 1fr 29mm;gap:1.6mm;align-items:center;margin-bottom:3.6mm}.knob p{margin:0;font-size:9.6pt;line-height:1.2}.knob p span{display:block}.knob p br{display:none}.knob p span+br+span{margin-top:1.4mm}.knob .r{text-align:right}
.mid{text-align:center;color:var(--ink);line-height:1.1}.mid b,.mid span{display:block}.mid b{font-size:10pt}.mid span{font:600 5.6pt/1.5 Inter,sans-serif;color:#444}.mid .dial{display:block;margin:0 auto .3mm}
.strip{display:grid;grid-template-columns:1fr 60mm;gap:5mm;border-top:.4mm dotted #111;padding-top:2.6mm}.strip h4{margin:0 0 1.4mm;font-size:11.5pt;color:var(--ink);line-height:1}.pet{display:flex;gap:2.4mm;margin-bottom:1.6mm}.pet .wave{width:10mm;height:5mm;flex:none;color:var(--ink);margin-top:.6mm}.pet p{margin:0;font-size:8.9pt;line-height:1.24}
.pals{display:grid;grid-template-columns:repeat(3,1fr);gap:2mm;text-align:center;color:var(--ink)}.pals b{display:block;font-size:8pt;line-height:1.15;margin-top:.8mm;color:#111}.pals .friends{width:17mm}
"""
html = f'<!doctype html><html lang="en"><meta charset="utf-8"><title>BrainGuide manual</title><style>{CSS}</style><body>{"".join(out)}</body></html>'
(B / "manual.html").write_text(html)
print(f"build/manual.html: {len(out)} pages")
