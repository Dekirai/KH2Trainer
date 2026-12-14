// Run with Node and Playwright installed. Set CHROME_BINARY to test an installed Chromium build.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { chromium } = require("playwright");

const html = fs.readFileSync(path.resolve(__dirname, "../../src/KH2Trainer.Twitch/Overlay/overlay.html"), "utf8");
const hints = [
    ["rare-gear-hunt", "Viewer: Raritätenjagd · Akasha-Chronik · Magus Magnus (1 % Basis) · Hollow Bastion / Radiant Garden · Wohnviertel"],
    ["material-hunt", "Viewer: Materialjagd · Mogry-Lager 2× Finstersplitter · Klappersoldat (8 % Basis) · Das Land der Drachen · Rekrutenlager"],
    ["minigame-challenge", "Viewer: Jiminys Herausforderung · Die Welt die niemals war · XIII-Pilz: Nummer 1 · Mit 70 oder mehr Punkten beenden · 69 Punkte · Am Tagebuchziel gibt es unter anderem 1× Ruhekristall."],
    ["merchant-tip", "Viewer: Einkaufstipp · Ability-Ring · 80 Taler · Jessies Accessoire-Laden · Twilight Town · Einkaufspromenade: Tram-Forum"],
    ["puzzle-hint", "Viewer: Puzzle-Kompass · Zwiespalt, Teil 5 · Agrabah / Die Wunderhöhle: Schlund der Herausforderungen"],
    ["chest-sweep", "Viewer: Schatzrunde · Agrabah · Agrabah · Öffne 5 Materialtruhen · Finstersplitter, 2× Mithrilsplitter, Mithriltropfen, Freudensplitter"],
    ["treasure-hint", "Viewer: Treasure Map · The Land Of Dragons · Bamboo Grove · Dark Shard"],
];

// Include the longest generated German example from each remaining reward when
// invoked by run-combined.ps1. Keep the original standalone smoke checks.
if (process.argv[2]) {
    const groups = JSON.parse(fs.readFileSync(process.argv[2], "utf8"));
    for (const key of ["recipe-lead", "next-ability", "battle-bonus", "drive-training",
                       "enemy-exp", "training-world", "form-level-gift", "summon-level-gift",
                       "party-levels", "element-scan", "ap-check", "support-draw", "accessory-ap",
                       "movement-ranks", "jump-check", "growth-goal",
                       "mp-gift", "mp-halving", "charge-boost", "spell-check", "shortcut-check"]) {
        const sample = groups.find(g=>g.key===key && g.lang==="de");
        assert.ok(sample && sample.details.length,"Missing generated example for "+key);
        const longest = sample.details.reduce((a,b)=>a.length>=b.length?a:b);
        // Short MP results fit on one line with a short username. Exercise actual wrapping here.
        const viewer = ["mp-gift", "mp-halving", "charge-boost"].includes(key) ? "W".repeat(25) : "Viewer";
        hints.push([key, viewer + ": " + sample.title + " · " + longest]);
    }
}

async function main() {
    const browser = await chromium.launch({ executablePath: process.env.CHROME_BINARY, headless: true });
    try {
        const page = await browser.newPage({ viewport: { width: 420, height: 720 } });
        let event,active;
        const rounds=process.argv[3] ? JSON.parse(fs.readFileSync(process.argv[3],"utf8")) : [];
        if (process.argv[3]) {
            assert.equal(rounds.length,14);
            assert.equal(new Set(rounds.map(x=>JSON.stringify([x.key,x.lang,x.detail]))).size,14);
        }
        const errors = [];
        page.on("pageerror", e=>errors.push(e.message));
        await page.route("**/*", route => {
            if (new URL(route.request().url()).hostname !== "overlay.test") {
                errors.push("external request "+route.request().url());
                return route.abort();
            }
            if (new URL(route.request().url()).pathname === "/state.json") {
                return route.fulfill({ json: { active:active?[active]:[], queue:[], events:active?[]:[{...event,time:Date.now()}] } });
            }
            return route.fulfill({ contentType:"text/html", body:html });
        });
        for (const width of [420,380]) {
            await page.setViewportSize({ width, height:720 });
            for (const [key,text] of [...hints, ["heal","Viewer: Heal"]]) {
                const wrapText=key!=="heal";
                event={key,text,wrapText,image:false,color:"#5B9BFF"};
                await page.goto("http://overlay.test/");
                const title=page.locator(".toast .title");
                await title.waitFor();
                const layout=await title.evaluate(node=>{
                    const range=document.createRange(); range.selectNodeContents(node);
                    const rects=[...range.getClientRects()];
                    const box=node.closest(".card").getBoundingClientRect();
                    const textBox=node.getBoundingClientRect();
                    return {text:node.textContent, whiteSpace:getComputedStyle(node).whiteSpace,
                        lines:rects.length, cardWidth:box.width, height:box.height,
                        clipped:rects.some(rect=>rect.left<textBox.left-1 || rect.right>textBox.right+1 || rect.bottom>textBox.bottom+1 ||
                            rect.right>innerWidth+1 || rect.left<0 || rect.bottom>innerHeight)};
                });
                assert.equal(layout.text,text);
                assert.equal(layout.whiteSpace,wrapText?"normal":"nowrap");
                assert.equal(layout.clipped,false,JSON.stringify(layout));
                if (wrapText) assert.ok(layout.lines>1,JSON.stringify(layout));
                else assert.equal(layout.lines,1);
                if (width===420 || !wrapText) assert.equal(layout.cardWidth,380);
                else assert.equal(layout.cardWidth,356);
                console.log(width,key,layout.lines+" line(s)",layout.cardWidth+" px card");
            }
            if (rounds.length) {
                for (const sample of rounds) {
                    active={...sample,viewers:"Viewer",remaining:sample.duration/2,starting:false,image:false};
                    await page.goto("http://overlay.test/");
                    const node=page.locator(".card.active");
                    await node.waitFor();
                    const rendered=await node.evaluate(card=>{
                        const title=card.querySelector(".title"), time=card.querySelector(".time");
                        const inView=el=>{
                            const rect=el.getBoundingClientRect();
                            return el.scrollWidth<=el.clientWidth+1 && rect.left>=0 && rect.right<=innerWidth+1 &&
                                rect.top>=0 && rect.bottom<=innerHeight+1;
                        };
                        return {title:title.textContent, time:time.textContent, bar:card.querySelector(".bar>div").style.width,
                            sub:card.querySelector(".sub").textContent, full:inView(title) && inView(time)};
                    });
                    assert.equal(rendered.title,sample.title+(sample.detail?" · "+sample.detail:""));
                    assert.deepEqual([rendered.sub,rendered.time,rendered.bar,rendered.full],["Viewer","15s","50%",true]);
                }
                active=null;
                console.log(width+"px PASS "+rounds.length+" timed shortcut cards, two languages, six pairs and lock");
            }
        }
        assert.deepEqual(errors,[]);
    } finally { await browser.close(); }
}
main().catch(error=>{console.error(error);process.exitCode=1;});

