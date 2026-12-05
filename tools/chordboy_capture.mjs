// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ChordBoy contributors
// node tools/chordboy_capture.mjs OUTPUT.png [events.json]
// Replays input on the real Kidboy firmware compiled to WebAssembly
// (sh web/emu/build.sh --app chordboy). The speech store
// assets/speech/speech.cbsp is loaded as the device reads it from flash.
// Events: {type:'keys'|'buttons', mask}, {type:'enc',role,delta},
// {type:'midi',status,data1,data2}, {type:'render',frames} or {type:'wait',ms},
// {type:'snap',name} (PNG next to OUTPUT), {type:'record',on} (audio to
// OUTPUT's directory/scenario.wav), {type:'expect',probe,value} (asserts a
// web_* probe; pitch supplies the argument for pitch_owned). Button masks use Felucca's label order; enc roles: 0 SELECT,
// 1 ALGORITHM, 2 PRESETS, 3..6 K1..K4. No device access.
import fs from 'node:fs';
import path from 'node:path';
import {spawnSync} from 'node:child_process';
const [out='build/chordboy-wasm-screen.png',script]=process.argv.slice(2);
const dir=path.dirname(out);fs.mkdirSync(dir,{recursive:true});
const {instance}=await WebAssembly.instantiate(fs.readFileSync('build/chordboy-emu/felucca.wasm'),{});
const ex=instance.exports;ex._initialize();
const speech=fs.readFileSync('assets/speech/speech.cbsp');
new Uint8Array(ex.memory.buffer,ex.web_speech_buffer(),0x1A000).fill(255).set(speech);
if(ex.web_speech_bind()!==0)throw new Error('speech store did not bind');
ex.web_boot();
const rate=ex.web_sample_rate(),pcm=[];let recording=false;
function render(frames){
  while(frames>0){
    const n=Math.min(frames,4096);ex.web_render(n);frames-=n;
    if(recording){
      const l=new Float32Array(ex.memory.buffer,ex.web_out_l(),n),r=new Float32Array(ex.memory.buffer,ex.web_out_r(),n);
      const b=Buffer.alloc(n*4);
      for(let i=0;i<n;i++){b.writeInt16LE(Math.max(-32768,Math.min(32767,Math.round(l[i]*32768))),4*i);b.writeInt16LE(Math.max(-32768,Math.min(32767,Math.round(r[i]*32768))),4*i+2);}
      pcm.push(b);
    }
  }
}
function png(file){
  const fb=new Uint8Array(ex.memory.buffer,ex.web_screen(),240*240*2),rgb=Buffer.alloc(240*240*3);
  for(let i=0;i<240*240;i++){const v=fb[2*i]*256+fb[2*i+1];rgb[3*i]=(v>>11)*255/31;rgb[3*i+1]=((v>>5)&63)*255/63;rgb[3*i+2]=(v&31)*255/31;}
  const result=spawnSync('python3',['-c','from PIL import Image; import sys; Image.frombytes("RGB",(240,240),sys.stdin.buffer.read()).save(sys.argv[1],optimize=True)',file],{input:rgb,encoding:null});
  if(result.status)throw new Error(result.stderr.toString());
  console.log(file);
}
if(script)for(const e of JSON.parse(fs.readFileSync(script,'utf8'))){
  if(e.type==='keys')ex.web_keys(e.mask);
  else if(e.type==='buttons')ex.web_buttons(e.mask);
  else if(e.type==='enc')ex.web_enc(e.role,e.delta);
  else if(e.type==='midi')ex.web_midi(e.status,e.data1||0,e.data2||0);
  else if(e.type==='render')render(e.frames);
  else if(e.type==='wait')render(Math.round(e.ms*rate/1000));
  else if(e.type==='snap')png(path.join(dir,e.name+'.png'));
  else if(e.type==='record')recording=!!e.on;
  else if(e.type==='expect'){const got=ex['web_'+e.probe](e.pitch);if(got!==e.value)throw new Error(`expect ${e.probe}=${e.value}, got ${got}${e.note?' ('+e.note+')':''}`);}
  else if(e.type==='note');
  else throw new Error('Unknown event '+e.type);
}
else render(65536);
png(out);
if(pcm.length){
  const data=Buffer.concat(pcm),h=Buffer.alloc(44);
  h.write('RIFF',0);h.writeUInt32LE(36+data.length,4);h.write('WAVEfmt ',8);h.writeUInt32LE(16,16);h.writeUInt16LE(1,20);
  h.writeUInt16LE(2,22);h.writeUInt32LE(rate,24);h.writeUInt32LE(rate*4,28);h.writeUInt16LE(4,32);h.writeUInt16LE(16,34);
  h.write('data',36);h.writeUInt32LE(data.length,40);
  const wav=path.join(dir,'scenario.wav');fs.writeFileSync(wav,Buffer.concat([h,data]));
  console.log(wav,(data.length/4/rate).toFixed(1)+' s');
}
