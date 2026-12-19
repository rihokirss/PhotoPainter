// Rebuild assets/room.bin with Node, Playwright and the DejaVu Sans fonts.
// Run from the project root with CHROMIUM set if using a system browser.
const {chromium} = require('playwright');
const fs = require('node:fs');
(async () => {
  const browser = await chromium.launch({executablePath:process.env.CHROMIUM});
  try {
    const page = await browser.newPage();
    const data = await page.evaluate(() => {
      const canvas = document.createElement('canvas'), c = canvas.getContext('2d');
      canvas.width=480; canvas.height=800;
      const palette = ['#15161b','#ffffff','#ffd337','#d13730',null,'#224eae','#197c54'];
      function path(d,color,weight=0) {
        const p = new Path2D(d);
        if (weight) {
          c.lineWidth=weight; c.strokeStyle=palette[color]; c.lineJoin=c.lineCap='round'; c.stroke(p);
        } else { c.fillStyle=palette[color]; c.fill(p); }
      }
      function circle(x,y,r,color) {
        c.beginPath();c.arc(x,y,r,0,Math.PI*2);c.fillStyle=palette[color];c.fill();
      }
      function font(px) {c.font='bold '+px+'px "DejaVu Sans"';}
      const out=[];
      // Each byte gives a three-bit ink code and a five-bit run length minus one.
      function pack(w,h,mask=false) {
        const pixels=c.getImageData(0,0,w,h).data, runs=[];
        for(let i=0;i<pixels.length;i+=4) {
          let color=1,distance=1e9;
          if(mask) color=pixels[i+3]>=128?0:7;
          else palette.forEach((p,k)=>{
            if(!p)return;
            let d=0;
            for(let j=0;j<3;j++) d+=(pixels[i+j]-parseInt(p.substr(1+j*2,2),16))**2;
            if(d<distance) {distance=d;color=k;}
          });
          const n=runs.length-1;
          if(n>=0 && runs[n]>>5===color && (runs[n]&31)<31) runs[n]++;
          else runs.push(color<<5);
        }
        out.push(w&255,w>>8,h&255,h>>8,runs.length&255,runs.length>>8,...runs);
      }
      c.fillStyle='#fff'; c.fillRect(0,0,480,800);
      circle(316,113,78,2);
      path('M0 166 Q47 138 89 161L155 190H0Z M360 186Q445 145 480 162V210H350Z',6);
      path('M0 181H480V249Q353 294 205 261T0 255Z',5);
      for(const [x,y,w] of [[211,188,119],[259,197,105],[238,206,109],[273,216,62],[264,225,42],[295,235,41],[291,247,23]]) path('M'+x+' '+y+'h'+w,2,4);
      for(const [x,y,w] of [[16,223,56],[84,232,96],[181,221,35],[369,208,37],[336,238,70],[145,243,62],[429,194,41],[390,250,44],[22,242,48]]) path('M'+x+' '+y+'h'+w,1,3);
      path('M0 118L48 132L81 159L112 164L148 180L172 181L211 208L166 212L73 208L0 216Z',0);
      path('M0 94L30 125L83 158L119 166L175 188L184 197L143 191L74 184L45 198L0 199Z',6);
      for(const [x,y,h] of [[13,156,114],[47,159,83],[71,175,65],[91,179,42],[425,187,45],[449,179,71],[475,185,88]]) {
        c.save();c.translate(x,y);c.scale(h/100,h/100);
        path('M0 -100L-14 -64H-8L-23 -38H-14L-32 -11H-4V1H4V-11H32L14 -38H23L8 -64H14Z',0);c.restore();
      }
      path('M392 197L428 181L455 184L480 168V204L423 200Z',0);
      // Striped lighthouse.
      path('M118 177L128 75H155L166 184Z',1);
      path('M118 177L128 75H155L166 184',0,4);
      path('M127 86H156L159 110H124Z M122 135H161L164 158H120Z',3);
      path('M119 76H164M141 23V39M127 74V51H155V74M140 123V126M139 176V167',0,5);
      path('M119 51L141 32L164 51Z',3);
      path('M134 56H148V69H134Z',2);
      path('M197 67Q208 65 214 74Q220 62 232 61M221 99Q228 97 234 104Q239 94 247 95M368 42Q376 41 382 49Q388 38 397 40',0,4);
      path('M71 487H409M71 704H409',0,2);
      font(27); c.fillStyle=palette[0];c.textAlign='center';
      c.fillText('Temperatuur',260,332);
      c.fillText('Õhuniiskus',260,555);
      path('M126 322V308a6 6 0 0 1 12 0V322a10 10 0 1 1-12 0Z',3,4);
      circle(132,330,5,3); path('M132 314V328',3,3);
      path('M147 523Q125 548 138 555Q147 562 156 555Q169 548 147 523Z',5);
      path('M140 547Q140 551 144 552',1,3);
      pack(480,800);
      c.textAlign='left'; c.fillStyle='#000';
      for(const size of [100,22]){
        font(size);
        for(const letter of '0123456789-,.%°C: '){
          c.clearRect(0,0,480,800);
          const w=Math.ceil(c.measureText(letter).width),h=Math.ceil(size*1.25);
          c.fillText(letter,0,size);
          pack(w,h,true);
        }
      }
      return out;
    });
    fs.writeFileSync('assets/room.bin',Buffer.from(data));
  } finally {await browser.close();}
})();
