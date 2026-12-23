<title>Level slicing catalogue</title>
{{HEADMETA}}<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Chakra+Petch:wght@500;600&family=IBM+Plex+Sans:wght@400;500;600&family=IBM+Plex+Mono:wght@400;500&display=swap">
<style>
/* Layout: one reading column for the argument, full-width bands for the map sheets. A single dark look by choice: the maps are dark-ground pictures and read badly on white. */
:root{
  color-scheme:dark;
  --bg:#0b0f12; --panel:#121a1f; --panel2:#18232a; --line:#24333c;
  --fg:#d7e0e3; --dim:#8a9aa2; --cut:#f2dc6b; --scan:#57c7b6; --warn:#e2785c; --ok:#8fd08a;
  --display:"Chakra Petch","Trebuchet MS",sans-serif; --body:"IBM Plex Sans",system-ui,sans-serif; --mono:"IBM Plex Mono",ui-monospace,Menlo,monospace;
}
body{background:var(--bg);color:var(--fg);font-family:var(--body);font-size:16px;line-height:1.6}
.wrap{max-width:1180px;margin:0 auto;padding-block:40px 80px;padding-left:max(16px,env(safe-area-inset-left,0px));padding-right:max(16px,env(safe-area-inset-right,0px));display:flex;flex-direction:column;gap:64px}
.col{max-width:68ch}
h1,h2,h3{font-family:var(--display);font-weight:600;text-wrap:balance;line-height:1.15;margin:0}
h1{font-size:clamp(2rem,5vw,3.2rem);letter-spacing:-.01em}
h2{font-size:1.7rem} h3{font-size:1.1rem}
p{margin:0}
section{display:flex;flex-direction:column;gap:20px}
.eyebrow{font-family:var(--mono);font-size:.75rem;letter-spacing:.14em;text-transform:uppercase;color:var(--scan)}
.lede{font-size:1.15rem;color:var(--fg)}
.dim{color:var(--dim)}
.facts{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:1px;background:var(--line);border:1px solid var(--line)}
.facts div{background:var(--panel);padding:14px 16px;display:flex;flex-direction:column;gap:2px}
.facts b{font-family:var(--display);font-size:1.7rem;font-variant-numeric:tabular-nums;color:var(--cut)}
.facts span{font-size:.85rem;color:var(--dim)}
.shot,.lev{all:unset;cursor:zoom-in;display:block;box-sizing:border-box}
.shot:focus-visible,.lev:focus-visible,.close:focus-visible{outline:2px solid var(--scan);outline-offset:2px}
.shot img{display:block;width:100%;height:auto;border:1px solid var(--line);filter:brightness(1.25)}
.hero{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:28px;align-items:start}
.hero .shot img{filter:none}
.legend{display:grid;grid-template-columns:auto 1fr;gap:8px 12px;font-size:.9rem;align-items:center}
.sw{width:22px;height:12px;display:inline-block}
.rules{display:grid;gap:14px;counter-reset:r;padding:0;margin:0;list-style:none}
.rules li{counter-increment:r;display:grid;grid-template-columns:2.2rem minmax(0,1fr);gap:4px 0}
.rules li::before{content:counter(r);font-family:var(--mono);color:var(--cut);grid-column:1;grid-row:1}
.rules li>*{grid-column:2}
.rules b{font-weight:600}
.kinds{display:grid;gap:28px}
.kind{display:grid;grid-template-columns:minmax(0,260px) minmax(0,1fr);gap:8px 24px;align-items:start;border-top:1px solid var(--line);padding-top:18px}
.kind header{display:flex;align-items:baseline;gap:12px}
.kind .count{font-family:var(--mono);color:var(--cut);font-variant-numeric:tabular-nums}
.kind p{grid-column:1;font-size:.93rem;color:var(--dim)}
.kind .shot{grid-column:2;grid-row:1/span 2}
.levels{display:grid;grid-template-columns:repeat(auto-fill,minmax(210px,1fr));gap:14px}
.lev{background:var(--panel);border:1px solid var(--line);padding:8px;display:flex;flex-direction:column;gap:6px}
.lev img{width:100%;height:190px;object-fit:contain;background:#080a0c}
.levhead{display:flex;justify-content:space-between;align-items:center;gap:8px;font-family:var(--mono)}
.levmeta{font-size:.78rem;color:var(--dim)}
.tag{font-size:.7rem;padding:1px 6px;border:1px solid currentColor;white-space:nowrap}
.tag.good{color:var(--ok)} .tag.part{color:var(--cut)} .tag.whole{color:var(--warn)}
table{border-collapse:collapse;width:100%;font-size:.92rem}
th,td{text-align:left;padding:8px 12px;border-bottom:1px solid var(--line);vertical-align:top}
th{font-family:var(--mono);font-weight:500;font-size:.75rem;letter-spacing:.08em;text-transform:uppercase;color:var(--dim)}
td.n{font-variant-numeric:tabular-nums;font-family:var(--mono);color:var(--cut)}
.scroll{overflow-x:auto}
.two{display:grid;grid-template-columns:repeat(auto-fit,minmax(300px,1fr));gap:28px}
.gens{display:grid;grid-template-columns:repeat(auto-fit,minmax(320px,1fr));gap:24px}
.gen{margin:0;display:flex;flex-direction:column;gap:8px}
.gen figcaption{font-size:.88rem;color:var(--dim)} .gen b{color:var(--fg);font-family:var(--mono);font-weight:500}
.note{border-left:3px solid var(--warn);background:var(--panel);padding:12px 16px;font-size:.95rem}
.opts td:first-child{font-family:var(--mono);white-space:nowrap;color:var(--scan)}
ul.plain{margin:0;padding-left:1.1rem;display:grid;gap:6px}
dialog{border:1px solid var(--line);background:#06080a;color:var(--fg);padding:0;max-width:96vw;max-height:94vh}
dialog::backdrop{background:rgba(0,0,0,.8)}
dialog figure{margin:0;display:flex;flex-direction:column}
dialog img{max-width:96vw;max-height:84vh;object-fit:contain;display:block}
dialog figcaption{padding:10px 14px;font-size:.9rem;display:flex;justify-content:space-between;gap:16px;align-items:center}
.close{all:unset;cursor:pointer;font-family:var(--mono);color:var(--cut);padding:4px 10px;border:1px solid var(--line)}
@media (max-width:760px){.hero,.kind{grid-template-columns:minmax(0,1fr)}.kind .shot{grid-column:1;grid-row:auto}}
</style>

<div class="wrap">

<header class="col" style="display:flex;flex-direction:column;gap:16px">
  <span class="eyebrow">ALTEngine · procedural levels · first catalogue</span>
  <h1>Every level, cut into pieces that join</h1>
  <p class="lede">A tool now reads all 45 levels and a first set of rules cuts each one into corridors, bends, junctions, rooms, halls, doors and set pieces, recording every opening so that pieces can be matched. This page shows the cuts, the pieces, layouts built from them, and what would be built next.</p>
  <p class="dim">Nothing here is in the game yet. The cuts are a machine's first pass, to be accepted, renamed or refused piece by piece.</p>
</header>

<div class="facts">
  <div><b>45</b><span>levels read, 36 different grounds</span></div>
  <div><b>{{NPIECES}}</b><span>pieces from the 36 grounds</span></div>
  <div><b>{{NSTRAIGHT}}</b><span>straight runs that can be stretched</span></div>
  <div><b>{{NDOORS}}</b><span>doors, all one footprint</span></div>
  <div><b>{{PAIRS}}</b><span>ways two pieces can meet at a matching opening</span></div>
  <div><b>{{GOOD}} / {{PART}} / {{WHOLE}}</b><span>levels that cut cleanly / in part / hardly</span></div>
</div>

<section>
  <div class="col"><span class="eyebrow">How a level is cut</span><h2>Cut only where both sides are the same corridor</h2></div>
  <div class="hero">
    <button class="shot" data-img="img/lev111.jpg" data-cap="1.1.1 cut into 43 pieces"><img src="img/lev111.jpg" alt="Level 1.1.1 seen from above with its pieces tinted and the cuts drawn in yellow"></button>
    <div style="display:flex;flex-direction:column;gap:20px">
      <p>Level 1.1.1, from above, drawn from its own floor textures. The yellow lines are the cuts. Each tint is one piece.</p>
      <ol class="rules">
        <li><b>Doors come out first.</b><span class="dim">A door and its frame are four cells in a row. Each becomes a piece of its own, so every doorway is a join.</span></li>
        <li><b>Find the clean cuts.</b><span class="dim">A line across a passage is clean when the row of cells on each side is the same width, between the same walls, at the same floor height, with no ramp. The walls run straight through, so nothing is torn.</span></li>
        <li><b>Stacks of clean cuts are straight runs.</b><span class="dim">Three or more in a row, at least as long as wide, make a straight corridor piece.</span></li>
        <li><b>What is left between them are the nodes.</b><span class="dim">Bends, junctions, rooms and halls, named by size and by how many openings they have.</span></li>
        <li><b>Big nodes are cut again at their necks.</b><span class="dim">A piece over 110 cells is split at its narrowest clean cut if both parts keep at least 24 cells.</span></li>
        <li><b>What still will not cut is a set piece.</b><span class="dim">It stays whole.</span></li>
      </ol>
      <div class="legend">
        <span class="sw" style="background:var(--cut)"></span><span>a cut, and so an opening</span>
        <span class="sw" style="background:#fff"></span><span>a door piece</span>
        <span class="sw" style="background:#ff3c3c;border-radius:50%;width:12px"></span><span>a creature</span>
        <span class="sw" style="background:#50dcff;width:12px"></span><span>a pickup</span>
        <span class="sw" style="border:2px solid #ffa000;box-sizing:border-box"></span><span>a lift platform</span>
        <span class="sw" style="border:1px solid #be783c;box-sizing:border-box;width:12px"></span><span>a vent shaft cell</span>
        <span class="sw" style="background:#ff96dc;width:12px;clip-path:polygon(50% 0,100% 100%,0 100%)"></span><span>a steam or flame jet</span>
      </div>
      <p class="dim" style="font-size:.9rem">The pictures are mirrored left to right against the game's own map so that floor numbers and signs read the right way.</p>
    </div>
  </div>
</section>

<section>
  <div class="col"><span class="eyebrow">Why they blend</span><h2>An opening is a width and a height</h2>
  <p>Each cut records how many cells wide it is and the clearance from floor to ceiling. Two pieces join without a seam when those match. Floor height does not have to match: a whole piece can be raised or lowered, because heights in a level are plain numbers per cell.</p></div>
  <div class="two">
    <div class="scroll"><table><thead><tr><th>Opening width</th><th>Clearance</th><th>How many</th></tr></thead><tbody>{{PROF}}</tbody></table></div>
    <div style="display:flex;flex-direction:column;gap:14px">
      <p>One size dominates: <b>4 cells wide, 48 units high</b>, {{MAIN}} corridor mouths. It is also the door's size: {{DOORSTD}} door-side openings measure exactly that, which is why the doors can stand between any two pieces.</p>
      <p>So a door is the universal adaptor. Where two pieces differ in texture set or ceiling, a door between them hides the change, as the original levels do.</p>
      <p><b>Doors keep to their surroundings.</b> Each level has its own door frames, up to four, drawn from its own texture set; {{FRAMESETS}} of the 37 sets use more than one. The catalogue records each door's frame and set, and the assembler hangs a door only on a piece from the door's own set. Where the biome changes, the door belongs to the side being left.</p>
      <p>Counting every pair of level openings of the same size gives <b>{{PAIRS}}</b> ways for two pieces to meet, before quarter turns, stretched corridors or raised floors. With dozens of pieces in a level, the layouts do not run out.</p>
      <p class="dim">A cell is 512 world units. Heights are in units of 32, so 48 is 1,536.</p>
    </div>
  </div>
</section>

<section>
  <div class="col"><span class="eyebrow">The pieces</span><h2>Ten kinds</h2>
  <p>Counts are over the 36 different grounds. Each sheet is a sample; captions give level, piece number, size and openings.</p></div>
  <div class="kinds">{{KINDS}}</div>
</section>

<section>
  <div class="col"><span class="eyebrow">The awkward parts</span><h2>Vents, jets, lifts and queens</h2>
  <p>These are what make the later levels what they are, so each is catalogued with the piece it sits in and travels with it.</p></div>
  <div class="two">
    <div style="display:flex;flex-direction:column;gap:14px">
      <h3>Vents and jets</h3>
      <p>{{VENTCELLS}} vent shaft cells in {{VENTPIECES}} pieces: the low runs, where the ceiling is 24 to 28 units above the floor against 36 to 48 in a corridor. They stay where the designer put them inside the piece.</p>
      <p>{{JETS}} steam and flame jets in {{JETPIECES}} pieces, level and upright. A jet is a record like a creature, with its own switch-off trigger, so it moves with its piece and its trigger moves with it.</p>
      <h3>Queen chambers</h3>
      <p>Three, in 1.6.2, 2.6.3 and 3.9.1. Each is a piece of its own kind, used whole. The queen's death runs the commands that end the level, so a chamber is a ready-made finale: the last piece of the last level of a run.</p>
    </div>
    <div style="display:flex;flex-direction:column;gap:14px">
      <h3>Lifts: {{NLIFTS}} of them</h3>
      <div class="scroll"><table><tbody>{{LIFTROWS}}</tbody></table></div>
      <p class="dim" style="font-size:.9rem">3.7.1 alone has 27, 3.5.1 has 17, 1.4.1 and 3.8.1 16 each. Every lift counts triggers before it moves, as doors do, so the lift, its switch and its trigger are kept as one group. A piece holding a lift is never cut through the platform.</p>
    </div>
  </div>
  <figure class="gen" style="max-width:520px"><button class="shot" data-img="img/gen_finale.jpg" data-cap="A run's last level: colony pieces leading to the queen chamber of 1.6.2"><img loading="lazy" src="img/gen_finale.jpg" alt="A layout of colony pieces ending in a queen chamber"></button>
  <figcaption><b>A finale · seed {{FINSEED}}</b> {{FINPIECES}} pieces from the colony levels, the route ending in the queen chamber of 1.6.2 in place of an exit.</figcaption></figure>
</section>

<section>
  <div class="col"><span class="eyebrow">Enemies</span><h2>Who lives in a generated level</h2>
  <p>The disc places {{NCREATURES}} creatures of 14 types over the 36 grounds. A piece remembers who stood in it, which is the default. Types, numbers and positions can all vary from there.</p></div>
  <div class="two">
    <div class="scroll"><table><thead><tr><th>Type</th><th>On the disc</th></tr></thead><tbody>{{CREATUREROWS}}</tbody></table></div>
    <div style="display:flex;flex-direction:column;gap:14px">
      <div class="scroll"><table class="opts"><thead><tr><th>Setting</th><th>What it does</th></tr></thead><tbody>
      <tr><td>As placed</td><td>Each piece keeps its own creatures. The default.</td></tr>
      <tr><td>Remix</td><td>Same numbers, types drawn afresh from the biome's own list.</td></tr>
      <tr><td>Sparse · Swarm</td><td>Fewer or more, by a budget per cell of floor.</td></tr>
      <tr><td>Expanded</td><td>A toggle. Lifts the original's ceilings: more creatures in a level than any original level has, and more types in one level.</td></tr>
      </tbody></table></div>
      <p>No original level has more than <b>{{MXCRE}}</b> creatures or <b>{{MXTYPES}}</b> types, and each level's header names which types' pictures are loaded. ALTEngine need not keep to that. The original game must.</p>
      <p class="note">Expanded and export do not mix. A level saved for the original game has to stay inside the disc's figures, so turning Original format on turns Expanded off and says why.</p>
    </div>
  </div>
</section>

<section>
  <div class="col"><span class="eyebrow">Every level</span><h2>All 45, cut</h2>
  <p>"Reusable" is the share of a level's floor that ends up in pieces of 450 cells or fewer. The early colony levels, the bonus stages and 2.6.2 cut almost completely. The queen arenas and the open multi-floor levels hardly cut at all, and are better kept as set pieces. Select a level to see it larger.</p></div>
  <div class="levels">{{CARDS}}</div>
</section>

<section>
  <div class="col"><span class="eyebrow">Proof that they join</span><h2>Layouts built from the pieces</h2>
  <p>A trial assembler takes a seed, starts from a level's start piece, and keeps attaching pieces whose openings match, turning them through quarter turns, never overlapping, until it has enough. A door is only hung on a piece from its own texture set. Then it places an exit and caps what is left with one-opening rooms. Same seed, same layout.</p></div>
  <div class="gens">{{GENS}}</div>
  <p class="note">These four are pictures only, with pieces from many levels. Red squares are openings it could not cap. Creatures and pickups are not drawn. They show that the openings match and that the result looks like the game. The next section is the part that plays.</p>
</section>

<section>
  <div class="col"><span class="eyebrow">Proof that they play</span><h2>Real level files from the pieces</h2>
  <p>The assembler's plan is now written out as a level file in the original's own format, and the game loads and plays it. Each piece brings its cells and faces, its objects, creatures, pickups and doors, its scripts and its path nodes. A piece is raised or lowered so that floors meet, and turned by quarter turns where that helps. An opening that nothing joins is walled up.</p></div>
  <div class="gens">
    <figure class="gen"><button class="shot" data-img="img/join_111_3.jpg" data-cap="Seed 3: 10 pieces of 1.1.1, six of them turned"><img loading="lazy" src="img/join_111_3.jpg" alt="Plan of a level joined from ten pieces of level 1.1.1"></button>
    <figcaption><b>1.1.1 · seed 3</b> 10 pieces, 6 turned, 39 by 46 cells, 2 doors, 1 creature. Played: the door, the corridor, the steps and the room above them.</figcaption></figure>
    <figure class="gen"><button class="shot" data-img="img/join_111_8.jpg" data-cap="Seed 8: 11 pieces of 1.1.1, nine of them turned"><img loading="lazy" src="img/join_111_8.jpg" alt="Plan of a level joined from eleven pieces of level 1.1.1"></button>
    <figcaption><b>1.1.1 · seed 8</b> 11 pieces, 9 turned, 39 by 38 cells, 3 doors, 3 creatures, 14 objects.</figcaption></figure>
    <figure class="gen"><button class="shot" data-img="img/join_111_6.jpg" data-cap="Seed 6: 15 pieces of 1.1.1, eight of them turned"><img loading="lazy" src="img/join_111_6.jpg" alt="Plan of a level joined from fifteen pieces of level 1.1.1"></button>
    <figcaption><b>1.1.1 · seed 6</b> 15 pieces, 8 turned, 70 by 40 cells, 4 doors, 12 creatures, 19 objects.</figcaption></figure>
    <figure class="gen"><button class="shot" data-img="img/join_play.jpg" data-cap="Seed 3 in ALTEngine: past the start door, and the room at the top of the steps"><img loading="lazy" src="img/join_play.jpg" alt="Two views from inside the joined level, running in ALTEngine"></button>
    <figcaption><b>Seed 3 in the engine</b> Past the start door, and the room at the top of the steps.</figcaption></figure>
  </div>
  <ul class="plain">
    <li><b>What turning changes.</b> Vertices and cells, and everything that names a direction: stairs and ramps, diagonal walls, the facing of creatures and objects, a door's line, the start angle. Stairs were checked against the game's own floor-height rule in all four turns.</li>
    <li><b>All twelve seeds tried on 1.1.1 end at an exit that can be walked to.</b> Without turning it was about half. Two of the files were played in the engine, part of the way.</li>
    <li><b>One source level per file so far.</b> Mixing levels needs their textures, lights and door models merged, within the five-page limit.</li>
    <li><b>Lift pieces are never turned.</b> A lift's platform is drawn from its first cell with no turn of its own. The same goes for objects wider than one cell.</li>
    <li><b>128 cells each way at most.</b> Coordinates in a level file are 16-bit. Larger worlds need a wider format of our own, or levels in parts.</li>
    <li><b>A locked door whose switch was left behind is hung unlocked,</b> so that a route is never shut for good.</li>
  </ul>
</section>

<section>
  <div class="col"><span class="eyebrow">Every last component</span><h2>What travels with a piece</h2></div>
  <div class="scroll"><table><thead><tr><th>Component</th><th>How it is carried</th><th>State</th></tr></thead><tbody>
  <tr><td>Floor, walls, ceiling</td><td>The cells and every face standing on them, moved and turned together. Ramp and diagonal-wall codes are turned with them.</td><td>Cells catalogued. Faces not yet split per piece.</td></tr>
  <tr><td>Doors</td><td>Each is its own piece with its lock, its frame and its texture set: {{NDOORS}} in all, 20 opened by a switch elsewhere, 6 shot open.</td><td>Catalogued</td></tr>
  <tr><td>Vents and jets</td><td>Vent shafts stay in their piece. Steam and flame jets move with it, with the trigger that shuts them off.</td><td>Catalogued</td></tr>
  <tr><td>Queen chambers</td><td>Three, each a finale piece: the queen's death ends the level.</td><td>Catalogued</td></tr>
  <tr><td>Creatures, eggs, pickups, crates</td><td>Listed per piece as the level designer placed them. The generator can keep them, thin them or swap them by difficulty.</td><td>Catalogued</td></tr>
  <tr><td>Switches and triggers</td><td>Each trigger's chain of commands is followed to what it acts on. {{TRIGLOCAL}} of {{TRIGALL}} stay inside one piece and travel with it. The rest reach another piece: a switch here, a door there.</td><td>Followed for doors, lifts, pickups, creatures. Lights not yet.</td></tr>
  <tr><td>Remote switch and door pairs</td><td>Kept as a pair. The generator puts the door on the route and the switch on a branch before it: the game's own lock-and-key pattern.</td><td>Plan</td></tr>
  <tr><td>Lifts</td><td>A lift piece keeps its platform, travel and switch. It joins at both its low and high openings.</td><td>Catalogued as pieces. Two-height joins not yet.</td></tr>
  <tr><td>Lights and texture animations</td><td>Up to 128 lights and the animators a piece's faces use are renumbered into the new level.</td><td>Plan</td></tr>
  <tr><td>Path nodes</td><td>The creatures' route network. Rebuilt for the joined level instead of copied, since it must cross the joins.</td><td>Plan</td></tr>
  <tr><td>Texture sets</td><td>Each level names its own set; there are 37 different ones. ALTEngine can load several at once. The original cannot.</td><td>Measured</td></tr>
  <tr><td>Set pieces</td><td>Queen arenas and the open complexes, used whole as a finale or a hub.</td><td>Catalogued</td></tr>
  <tr><td>Multiplayer maps</td><td>Cut like the rest. Their four start points give the rule for placing players in a generated deathmatch or co-op map.</td><td>Catalogued</td></tr>
  </tbody></table></div>
</section>

<section>
  <div class="col"><span class="eyebrow">What a player would choose</span><h2>The seed screen, as proposed</h2>
  <p>Everything below comes from one seed and these settings, so two players who type the same values get the same level, alone or over the network.</p></div>
  <div class="scroll"><table class="opts"><thead><tr><th>Setting</th><th>Choices</th><th>What it changes</th></tr></thead><tbody>
  <tr><td>Seed</td><td>Any number or word</td><td>The whole layout. Shown on the map screen so it can be shared.</td></tr>
  <tr><td>Size</td><td>Burst · Standard · Sprawl · Maze · Endless</td><td>How many pieces. Endless builds on as you walk and has no exit.</td></tr>
  <tr><td>Biome</td><td>Colony · Prison · Ship · Weave</td><td>Which levels the pieces come from. Weave changes biome at doors.</td></tr>
  <tr><td>Shape</td><td>Corridors · Rooms · Loops · Vertical</td><td>The mix of kinds: more straights and bends, more halls, more junctions, more ramps and lifts.</td></tr>
  <tr><td>Campaign</td><td>Single level · Short run of 3 · Full run of 10 or more · Random order of the originals</td><td>How many levels and how they chain. A queen set piece closes a run.</td></tr>
  <tr><td>Population</td><td>As placed · Remix · Sparse · Swarm</td><td>Whether the pieces keep their own creatures and pickups.</td></tr>
  <tr><td>Expanded</td><td>Off · On</td><td>More creatures and more creature types in a level than the original game supports.</td></tr>
  <tr><td>Locks</td><td>None · Some · Many</td><td>How many switch-and-door pairs sit on the route.</td></tr>
  <tr><td>Mode</td><td>Single player · Co-op · Deathmatch</td><td>Start points and exit rule. Deathmatch can move to the next seed after each map.</td></tr>
  <tr><td>Original format</td><td>Off · On</td><td>Holds the level inside what the original game can load, and allows saving it as a level file. Turns Expanded off.</td></tr>
  </tbody></table></div>
</section>

<section>
  <div class="col"><span class="eyebrow">Export</span><h2>Saving a generated level in the original format</h2>
  <p>A side line, not a requirement. A generated level is the same kind of data as an original one, so it can be written out as a level file for the DOS game or for other tools. That means staying inside what the format and the original game allow. These are the largest values found on the disc, which are safe by proof; the format's own ceilings are mostly higher.</p></div>
  <div class="two">
    <div class="scroll"><table><thead><tr><th>Per level</th><th>Largest on disc</th></tr></thead><tbody>
    <tr><td>Grid</td><td class="n">{{MXX}} × {{MXX}} cells</td></tr><tr><td>Walkable cells</td><td class="n">{{MXWALK}}</td></tr><tr><td>Faces</td><td class="n">{{MXFACES}}</td></tr>
    <tr><td>Doors · lifts</td><td class="n">{{MXDOORS}} · {{MXLIFTS}}</td></tr><tr><td>Creatures · types</td><td class="n">{{MXCRE}} · {{MXTYPES}}</td></tr><tr><td>Creature records with jets</td><td class="n">{{MXREC}}</td></tr><tr><td>Pickups · objects</td><td class="n">{{MXPICK}} · {{MXOBJ}}</td></tr>
    <tr><td>Triggers · commands</td><td class="n">64 · 64, fixed</td></tr><tr><td>Lights</td><td class="n">128, fixed</td></tr><tr><td>Path nodes</td><td class="n">{{MXPATH}}</td></tr><tr><td>Texture pages</td><td class="n">{{MXPAGES}}</td></tr></tbody></table></div>
    <ul class="plain">
      <li><b>One texture set.</b> An exported level must draw from a single set, so either all its pieces come from levels that share one, or a new set is packed from the textures actually used, within the page count.</li>
      <li><b>64 triggers and 64 commands.</b> The tightest limit. The generator counts them as it adds pieces and stops adding scripted pieces when the table is full.</li>
      <li><b>Creatures.</b> Numbers and types stay at or under the disc's largest, and the header names the types used, so the game loads their pictures.</li>
      <li><b>Size.</b> "Sprawl" and larger will not fit. With Original format on, the size choices stop where the limits do.</li>
      <li><b>Not yet checked:</b> how much the original game itself tolerates beyond the disc's largest values. That needs testing in the DOS game before export is promised.</li>
    </ul>
  </div>
</section>

<section class="col">
  <span class="eyebrow">Order of work</span><h2>What gets built, in order</h2>
  <ol class="rules">
    <li><b>The catalogue is gone through by hand.</b><span class="dim">Pieces accepted, renamed, merged or refused, favourites marked. The halls and set pieces most need an eye; the rules get the corridors right on their own.</span></li>
    <li><b>Cut the faces, not only the cells.</b><span class="dim">Done for one level at a time, with turning: see the joined levels above. Next: pieces from different levels in one file, and lifts.</span></li>
    <li><b>The generator proper, in the engine.</b><span class="dim">In: the same cutting and joining, in the game, from one level or a mix of up to three. Each level is walked before it is accepted: a door stays locked where its switch is reached first, every door opens from both sides, and a lift that could strand the player goes up and down by itself. A second tool plays each level with the game's own door and lift code as a check. Where two pieces meet, the gaps above and below are walled and a frame stands in the join, in the texture the level's own posts and ribs wear.</span></li>
    <li><b>The seed screen and campaigns.</b><span class="dim">The seed screen is in: Explorer Mode, in the main menu once Options &gt; Modern &gt; Explorer Mode is on, with the seed, the source level, mixing up to three levels of an episode in one, the size, turning, creatures and pickups, and an endless run from seed to seed. Campaigns, co-op and deathmatch on generated maps come after.</span></li>
    <li><b>Export to the original format.</b></li>
    <li><b>The level editor.</b><span class="dim">It can start from the same catalogue: place pieces by hand, snap at openings, then edit cells. The assembler's rules become the editor's snapping.</span></li>
  </ol>
  <h3 style="margin-top:12px">Known weak spots in this first pass</h3>
  <ul class="plain dim">
    <li>Some pieces are still too big: the looping corridor in 1.1.1 came out as one 427-cell hall, and cave-like levels such as 3.1.1 cut unevenly.</li>
    <li>"Room" covers too much, from a two-cell alcove to a proper store. It wants splitting by size.</li>
    <li>Openings that sit on a step or a slope are recorded but not yet used for joining.</li>
    <li>Which levels share a ground was judged by size and piece count, not compared cell by cell.</li>
  </ul>
</section>

</div>

<dialog id="big"><figure><img id="bigimg" alt=""><figcaption><span id="bigcap"></span><button class="close" id="bigclose">Close</button></figcaption></figure></dialog>
<script>
const dlg=document.getElementById('big'),im=document.getElementById('bigimg'),cap=document.getElementById('bigcap');
document.querySelectorAll('[data-img]').forEach(b=>b.addEventListener('click',()=>{im.src=b.dataset.img;im.alt=b.dataset.cap;cap.textContent=b.dataset.cap;dlg.showModal();}));
document.getElementById('bigclose').addEventListener('click',()=>dlg.close());
dlg.addEventListener('click',e=>{if(e.target===dlg)dlg.close();});
</script>
