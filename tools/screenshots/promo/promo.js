const { chromium } = require('playwright');(async()=>{const b=await chromium.launch();const p=await b.newPage({viewport:{width:1280,height:640},deviceScaleFactor:2});
await p.goto('file://'+__dirname+'/promo.html');await p.evaluate(()=>document.fonts.ready);await p.screenshot({path:__dirname+'/../../../docs/promo.png'});await b.close()})();
