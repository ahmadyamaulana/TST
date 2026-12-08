// Dipakai oleh browser demo dan backend Node.js.
export function createSimulator(clock = Date.now) {
  const start = clock(); let manualUntil = 0, stopped = false, began = null, last = start, direction = 1;
  let s = { average:580, median:580, adcMin:550, adcMax:620, highCount:0, highPercent:0, baselineValue:580, sigma:11.4, thresholdValue:730, validSamples:100, dustStatus:false, sensorValid:true, calibrating:false, relayStatus:false, servoPos:0, acsRaw:2048, currentAmp:null, powerW:null, autoMode:true, uptimeSec:0, dustLimit:5, minOffset:150, sigmaMult:6, source:'simulation' };
  function update() {
    const now=clock(); const elapsed=Math.max(0,now-last); last=now;
    s.uptimeSec=Math.floor((now-start)/1000); s.dustStatus=s.highPercent>=s.dustLimit;
    let active=!stopped && ((s.autoMode&&s.dustStatus)||now<manualUntil);
    if(active && began===null) began=now;
    if(active && now-began>=20000){stopped=true;active=false;manualUntil=0;}
    if(!active) began=null;
    s.relayStatus=active;
    if(active){let phase=(direction===1?s.servoPos:180-s.servoPos)+elapsed*.18;phase=((phase%180)+180)%180;s.servoPos=Math.round(phase<=90?phase:180-phase);direction=phase<90?1:-1;}
    else{s.servoPos=Math.max(0,Math.round(s.servoPos-elapsed*.18));direction=1;}
    s.acsRaw=active?2150:2048;
    return {...s, stopped};
  }
  function command(c){
    if(typeof c.autoMode==='boolean'){s.autoMode=c.autoMode;stopped=false;manualUntil=0;began=null;}
    if(c.action==='STOP'){stopped=true;manualUntil=0;}
    if(c.action==='CLEAN_NOW'){stopped=false;manualUntil=clock()+10000;began=null;}
    if(c.action==='CALIBRATE'){if(s.relayStatus||s.dustStatus)throw Error('Kalibrasi hanya saat bersih dan aktuator mati');s.baselineValue=580;s.sigma=11.4;s.thresholdValue=730;}
    return update();
  }
  function setDust(p){ if(!Number.isInteger(p)||p<0||p>100)throw Error('Persentase harus bilangan bulat 0–100');s.highPercent=p;s.highCount=p;s.average=580+p*2;s.median=p>50?780:580;s.adcMin=p===100?760:550;s.adcMax=p>0?810:620;if(p<5)stopped=false;return update(); }
  return {status:update,command,setDust};
}
