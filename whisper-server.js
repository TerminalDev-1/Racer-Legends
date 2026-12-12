import {spawn} from "node:child_process";
import {createInterface} from "node:readline";
import {resolve} from "node:path";
import {existsSync} from "node:fs";

export function speechServer(server){
  const python=process.env.RACER_LEGENDS_PYTHON || resolve(process.env.LOCALAPPDATA||".","HandDrive","whisper","Scripts","python.exe");
  let worker, ready, jobs=[], idle;
  function shutdown(){
    clearTimeout(idle);
    const child=worker;
    worker=ready=null;
    child?.kill();
    for(const job of jobs.splice(0)){clearTimeout(job.timer);job.reject(Error("Speech worker stopped"))}
  }
  function warm(){
    if(!existsSync(python))throw Error("Run Voice setup first");
    clearTimeout(idle);
    idle=setTimeout(shutdown, 300000);
    if(ready)return ready;
    ready=new Promise((ok,fail)=>{
      const child=worker=spawn(python,["-u",resolve("whisper_worker.py")],
        {windowsHide:true,env:{...process.env,HF_HUB_OFFLINE:"1",HF_HUB_DISABLE_TELEMETRY:"1",OMP_NUM_THREADS:"4"}});
      const timeout=setTimeout(()=>lost(Error("Whisper startup timeout")),45000);
      function lost(error){
        clearTimeout(timeout);
        fail(error);
        if(worker===child)shutdown();
      }
      child.on("error",lost);
      child.stdin.on("error",lost);
      child.on("exit",()=>lost(Error("Whisper exited")));
      child.stderr.on("data",b=>console.warn(b.toString().slice(-260)));
      createInterface({input:child.stdout}).on("line",line=>{
        if(worker!==child)return;
        try{
          const data=JSON.parse(line);
          if(data.ready){clearTimeout(timeout);ok();return}
          const job=jobs.shift();
          clearTimeout(job.timer);
          if(data.error)job.reject(Error(data.error));else job.resolve(data);
        }catch(e){lost(e)}
      });
    });
    return ready;
  }
  server.httpServer?.once("close",shutdown);
  server.middlewares.use("/api/whisper",async(req,res)=>{
    const send=(status,data)=>{res.writeHead(status,{"Content-Type":"application/json","Cache-Control":"no-store"});res.end(JSON.stringify(data))};
    if(req.headers.origin && req.headers.origin!=="http://"+req.headers.host)return send(403,{});
    if(req.method!=="POST"||req.headers["content-type"]!=="audio/pcm")return send(405,{});
    try{
      const chunks=[];
      let size=0;
      for await(const part of req){
        size+=part.length;
        if(size>16000*2*20)return send(413,{});
        chunks.push(part);
      }
      if(size%2)return send(400,{});
      await warm();
      if(!size)return send(200,{ready:true});
      if(jobs.length>=3)return send(429,{});
      const result=await new Promise((resolve,reject)=>{
        const timer=setTimeout(shutdown,30000);
        jobs.push({resolve,reject,timer});
        worker.stdin.write(JSON.stringify({pcm:Buffer.concat(chunks).toString("base64"),assistant:req.headers["x-nova"]==="1"})+"\n");
      });
      send(200,result);
    }catch(e){console.warn("Whisper:",e.message);send(503,{error:"Local speech model unavailable"})}
  });
}
