import {command} from "./commands.js";

// The worklet delivers mono 20 ms blocks. Retain the onset of quiet speech
// and use a lower threshold after speech starts to keep consonants intact.
export function utterances(emit, assistant=false, started=()=>{}){
  let lead=[],clip=[],floor=.001,hot=0,gap=0,voiced=0;
  function finish(){
    const blocks=clip, valid=voiced>=6;
    clip=[];lead=[];hot=gap=voiced=0;
    if(!valid)return;
    const pcm=new Int16Array(blocks.length*320);
    blocks.forEach((b,i)=>{for(let j=0;j<b.length;j++)pcm[320*i+j]=Math.round(Math.max(-1,Math.min(1,b[j]))*32767)});
    emit(pcm);
  }
  function feed(block){
    let sum=0;
    for(const x of block)sum+=x*x;
    const level=Math.sqrt(sum/block.length);
    if(!clip.length){
      lead.push(block);
      if(lead.length>15)lead.shift();
      hot=level>Math.max(.0026,floor*2.7)?hot+1:0;
      if(!hot)floor+=.06*(Math.min(level,.02)-floor);
      if(hot>=2){clip=lead;lead=[];voiced=hot;started()}
    }else{
      clip.push(block);
      if(level>Math.max(.0018,floor*1.65)){gap=0;voiced++}else gap++;
      // One-word orders close fast. Longer sentences survive a thinking pause.
      if(gap>=(assistant?45:voiced<35?24:34)||clip.length>=900)finish();
    }
  }
  return {feed,finish};
}

export async function transcribe(pcm,assistant=false,signal){
  const response=await fetch("/api/whisper",{method:"POST",headers:{"Content-Type":"audio/pcm","X-Ara":assistant?"1":"0"},body:pcm,signal});
  if(!response.ok)throw Error("Whisper unavailable");
  return (await response.json()).text??"";
}

export function normalizedSpeech(raw){
  return raw.toLowerCase().trim().replace(/[.,!?]+$/,"").replace(/[-,]/g," ")
    .replace(/^(?:(?:yo|bro|brother|man|so|alright|just|um|uh|hey|okay|ok) +)+(?=\S)/,"")
    .replace(/^(?:nova|ara|arra|ahra|aura|era|ra)[ .:]+/,"").replace(/\s+/g," ").trim()
    .replace(/(?<=\S)(?: (?:please|bro|brother|sir|man|mate|thanks|thank you))+$/,"")
    .replace(/^drive (left|right)$/,"turn $1")
    .replace(/^(?:get|hit|it|make) rain(?:ed)?$/,"make it rain")
    .replace(/^blow down$/,"slow down")
    .replace(/^(?:get )?(?:out|ouch)$/,"get out")
    .replace(/\b(?:more|mild?e?s?|mouse) (per|an) hour\b/,"miles $1 hour")
    .replace(/\bm\.p\.h\b/g,"mph");
}
export function speechOrder(raw){
  const text=normalizedSpeech(raw);
  if(!text || /\b(?:do not|don't|never|not)\b/.test(text))return;
  return command(text);
}
