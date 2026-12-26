// Generate D3D11 passes from the three pinned MIT shaders. GLSL mat4 constructor
// stores columns, so HLSL uses vector * matrix with the same literal sequence.
const fs=require("node:fs");
const dir='third_party/Anime4K/';
let out='// Generated via node tools/convert.cjs\n'+fs.readFileSync(dir+'Anime4K_Upscale_CNN_x2_M.glsl','utf8').split('//!DESC')[0];
for(const [key,file] of Object.entries({upscale:'Upscale_CNN_x2_M',denoise:'Upscale_Denoise_CNN_x2_M',restore:'Restore_CNN_Soft_S'})){
 const passes=fs.readFileSync(dir+'Anime4K_'+file+'.glsl','utf8').replaceAll('\r','').split('//!DESC').slice(1);
 if(passes.length!==(key==='restore'?4:9))throw Error(file);
 out+='static const char* const '+key+'Sources[]={\n';
 for(const [i,p] of passes.entries()){
 let body=p.split('vec4 hook() {')[1].split('}')[0];
 if(p.includes('conv2d_last_tf_pos'))body='int2 q=int2(pos.xy); float4 r=src[0].Load(int3(q/2,0));return float4(saturate(baseTex.SampleLevel(linearS,uv,0).rgb+r[(q.y%2)*2+q.x%2]),1);';
 else{
 body=body.replace(/mat4\(([^)]+)\) \* ([^;]+);/g,(_,mat,exp)=>{
 let sample;
 if(exp.startsWith('go_')){
 const [,branch,x,y]=exp.match(/go_(\d+)\((-?\d).0, (-?\d).0\)/);
 sample='src[0].Load(int3(clamp(int2(pos.xy)+int2('+x+','+y+'),int2(0,0),int2(w-1,h-1)),0))';
 if(i)sample='max('+(branch==='1'?'-':'')+sample+',0.0)';
 }else{
 const n=Number(exp.slice(2));if(!Number.isInteger(n))throw Error(exp);
 sample='max('+(n%2?'-':'')+'src['+Math.floor(n/2)+'].Load(int3(int2(pos.xy),0)),0.0)';
 }
 return 'mul('+sample+',float4x4('+mat+'));';
 }).replaceAll('vec4','float4').replace('return result + MAIN_tex(MAIN_pos);','return float4(saturate(result.rgb+baseTex.SampleLevel(linearS,uv,0).rgb),1);');
 if(!body.includes('mul(')||body.includes('mat4'))throw Error(file+i);
 }
 out+='R"cnn(Texture2D<float4> src[7]:register(t0); Texture2D<float4> baseTex:register(t7); SamplerState linearS:register(s0);\nfloat4 main(float4 pos:SV_POSITION,float2 uv:TEXCOORD):SV_TARGET {uint w,h; src[0].GetDimensions(w,h);\n'+body+'})cnn",\n';
 }
 out+='};\n';
}
fs.writeFileSync('src/models.h',out);
