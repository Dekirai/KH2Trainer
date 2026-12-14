// Verifies the actual OBS template in Chromium against strings emitted by the combined trainer.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const crypto = require("node:crypto");
const { chromium } = require("playwright");

async function main() {
    const [overlay, samples, output] = process.argv.slice(2);
    if (!output) throw new Error("Usage: node check-combined.cjs <overlay.html> <combined-source-text.json> <screenshots>");
    const html = fs.readFileSync(overlay, "utf8");
    let groups = JSON.parse(fs.readFileSync(samples, "utf8"));
    const counts = {
        "chest-sweep": 356, "material-hunt": 7614, "rare-gear-hunt": 351, "recipe-lead": 16,
        "next-ability": 588, "battle-bonus": 85, "drive-training": 5040,
        "enemy-exp": 364, "training-world": 1287, "form-level-gift": 30, "summon-level-gift": 6,
        "party-levels": 1536, "element-scan": 1996,
        "accessory-ap": 3896, "ap-check": 1932, "support-draw": 8308,
        "movement-ranks": 3126, "jump-check": 154, "growth-goal": 4790,
        "mp-gift": 7215, "mp-halving": 254, "charge-boost": 1, "spell-check": 16480,
        "shortcut-check": 9822
    };
    const expected = Object.keys(counts).flatMap(key=>["en","de"].map(lang=>key+":"+lang)).sort();
    assert.deepEqual(groups.map(g=>g.key+":"+g.lang).sort(),expected,"Every formatter must provide both languages exactly once");
    for (const g of groups) {
        assert.ok(g.title.trim() && g.details.every(t=>typeof t==="string" && t.trim()),"Missing text for "+g.key);
        assert.equal(g.details.length,counts[g.key],"Sample count for "+g.key+" "+g.lang);
        assert.equal(new Set(g.details).size,counts[g.key],"Duplicate samples for "+g.key+" "+g.lang);
    }
    const partyOnly = process.argv.includes("--party-longest");
    if (partyOnly) {
        groups = groups.filter(g => g.key.endsWith("-hunt")).map(g => ({ ...g,
            details: g.details.filter(s => s.includes(g.lang === "de" ? "Mit Gruppe >99,99 %" : "With party >99.99%"))
                .sort((a,b) => b.length-a.length).slice(0,20) }));
    }
    fs.mkdirSync(output, { recursive: true });
    const browser = await chromium.launch({ executablePath: process.env.CHROME_BINARY, headless: true });
    console.log("Chromium", browser.version(), "source SHA-256", crypto.createHash("sha256").update(html).digest("hex"));
    const regular = "Viewer", wide = "W".repeat(25);
    const pack = (group, viewer, detail) => viewer + ": " + group.title + " · " + detail;
    let total = 0;
    try {
        const page = await browser.newPage({ viewport: { width: 420, height: 720 } });
        const errors = [];
        page.on("pageerror", e => errors.push(e.message));
        let current = {time:Date.now(),key:"heal",text:"Viewer: Heal",wrapText:false};
        await page.route("**/*",route => {
            const url = new URL(route.request().url());
            if (url.hostname !== "overlay.test") { errors.push("external request " + url.href);return route.abort(); }
            if (url.pathname === "/state.json") return route.fulfill({ json:{active:[],queue:[],events:[{image:false,color:"#5B9BFF",...current}]} });
            if (url.pathname === "/") return route.fulfill({ contentType:"text/html",body:html });
            return route.fulfill({status:404,body:""});
        });
        // Use the rendered card and text ranges rather than estimates from text length.
        const measure = texts => {
            function inspect(node, text, wrapped) {
                const title = node.querySelector(".title"), style=getComputedStyle(title);
                const box=title.getBoundingClientRect(), card=node.getBoundingClientRect();
                const range=document.createRange();range.selectNodeContents(title);
                const lines=Array.from(range.getClientRects());
                const last=document.createRange();
                const lastText=title.lastChild;
                last.setStart(lastText,Math.max(0,lastText.length-1));last.setEnd(lastText,lastText.length);
                const tail=last.getBoundingClientRect();
                const inside = r => r.x >= box.left-1 && r.y >= box.top-1 && r.right <= box.right+1 && r.bottom <= box.bottom+1 &&
                    r.x >= 0 && r.y >= 0 && r.right <= innerWidth+1 && r.bottom <= innerHeight+1 &&
                    r.top >= card.top-1 && r.bottom <= card.bottom+1;
                if(!lines.length || !tail.width || card.bottom>innerHeight+1 || title.textContent!==text || style.whiteSpace!==(wrapped?"normal":"nowrap") ||
                    !lines.every(inside) || !inside(tail) || (wrapped && (card.left<0 || card.right>innerWidth || style.textOverflow==="ellipsis")))
                    throw Error("Truncated or incorrect toast " + JSON.stringify({text,wrapped,lines:lines.map(r=>r.toJSON()),box:box.toJSON(),card:card.toJSON()}));
                return {lines:lines.length,height:card.height,width:card.width,chars:text.length,text};
            }
            const cards=document.getElementById("cards");
            let worst=null, longest=null;
            for(const item of texts) {
                const node=toastCard({key:item.key,text:item.text,wrapText:item.wrapped,color:"#5B9BFF",image:false});
                node.classList.remove("new");
                cards.replaceChildren(node);
                const entry=inspect(node,item.text,item.wrapped);
                if(!worst || entry.lines>worst.lines || (entry.lines===worst.lines && entry.chars>worst.chars)) worst=entry;
                if(!longest || entry.chars>longest.chars) longest=entry;
            }
            return {worst,longest};
        };
        let largest;
        for(const width of [380,420]) {
            await page.setViewportSize({width,height:720});
            current={time:Date.now(),key:"heal",text:"Viewer: Heal",wrapText:false};
            await page.goto("http://overlay.test/");
            await page.locator(".toast .title").waitFor();
            await page.evaluate(()=>document.fonts.ready);
            const base=await page.evaluate(measure,[{key:"heal",text:"Viewer: Heal",wrapped:false}]);
            assert.equal(base.worst.lines,1);
            for(const g of groups) {
                const checks=[...new Set(g.details.flatMap(detail=>[pack(g,regular,detail),pack(g,wide,detail)]))];
                assert.equal(checks.length,partyOnly ? 40 : counts[g.key]*2);
                if(g.key.endsWith("-hunt")) {
                    assert.ok(checks.some(t=>t.includes(g.lang==="de"?"Mit Gruppe":"With party")));
                    assert.ok(checks.some(t=>t.includes(g.lang==="de"?">99,99 %":">99.99%")));
                }
                let worst, longest;
                for(let start=0;start<checks.length;start+=256) {
                    const data=checks.slice(start,start+256).map(text=>({key:g.key,text,wrapped:true}));
                    const batch=await page.evaluate(measure,data);
                    if(!worst || batch.worst.lines>worst.lines ||
                        (batch.worst.lines===worst.lines && batch.worst.chars>worst.chars))worst=batch.worst;
                    if(!longest || batch.longest.chars>longest.chars)longest=batch.longest;
                }
                assert.equal(worst.width,width===380?356:380);
                total+=checks.length;
                console.log(width+"px",g.key,g.lang,checks.length+" layouts",worst.lines+" lines max",
                    longest.chars+" characters max",Math.round(worst.height)+"px high",worst.width+"px card",
                    JSON.stringify(worst.text));
                if(!largest || worst.lines>largest.lines) largest=worst;
                // Exercise the HTTP state-to-OBS path for a worst-wrapping text, then capture pixels.
                // Match the exact row after the CSS entry animation, including the final word.
                current={time:Date.now(),key:g.key,text:worst.text,wrapText:true};
                await page.goto("http://overlay.test/");
                const toast=page.locator(".toast.full-text:not(.new)");
                await toast.waitFor();
                assert.equal(await toast.locator(".title").innerText(),worst.text);
                const screenshot=path.join(output,width+"-"+g.key+"-"+g.lang+".png");
                await toast.screenshot({path:screenshot});
            }
        }
        assert.equal(total,partyOnly ? 320 : 8*Object.values(counts).reduce((a,b)=>a+b,0));
        assert.deepEqual(errors,[]);
        console.log("PASS",total,"bounded layouts, two languages,",groups.length/2,"rewards,",2*groups.length,"worst-case screenshots, and a one-line control at both widths. Longest rendered toast:",largest.lines,"lines.");
    } finally { await browser.close(); }
}

main().catch(e=>{console.error(e);process.exitCode=1;});
