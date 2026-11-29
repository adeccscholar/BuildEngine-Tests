// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Original procedural Direct3D 12 shader. No external textures or assets.
cbuffer ArenaState : register(b0) {
   float uTime;
   float uEnergy;
   float2 uPointer;
   float2 uResolution;
   float uShockTime;
   float uDetail;
};
struct VertexOut { float4 position:SV_Position; float2 uv:TEXCOORD0; };
VertexOut VSMain(uint id:SV_VertexID) {
   float2 p=float2((id<<1)&2,id&2);
   VertexOut o;
   o.position=float4(p*2.0-1.0,0.0,1.0);
   o.uv=p;
   return o;
}
float hash(float2 p) { return frac(sin(dot(p,float2(127.1,311.7)))*43758.5453); }
float3 spectrum(float v) { return 0.48+0.52*cos(6.28318*(float3(.05,.38,.72)+v)); }
float2 rotate(float2 p,float a) {
   float s=sin(a),c=cos(a);
   return float2(c*p.x-s*p.y,s*p.x+c*p.y);
}
float density(float3 p) {
   p.xz=rotate(p.xz,uTime*.27);
   p.xy=rotate(p.xy,uTime*.19);
   float torus=length(float2(length(p.xz)-1.10,p.y))-.21;
   float ribs=sin(atan2(p.z,p.x)*15.0+uTime*1.8)*.06;
   float knot=length(p-float3(sin(uTime*.7)*.8,
      cos(uTime*.5)*.4,0.0))-.37;
   return min(torus+ribs,knot);
}
float4 PSMain(VertexOut input):SV_Target {
   float2 uv=(input.uv-0.5)*float2(uResolution.x/max(1.0,uResolution.y),1.0);
   float3 origin=float3(0.0,0.0,4.9);
   float3 direction=normalize(float3(uv,-1.7));
   float3 color=float3(.002,.007,.020);
   float travel=0.0;
   float glow=0.0;
   float hit=0.0;
   float3 surface=0.0;
   [loop] for(int i=0;i<72;i++) {
      float3 samplePosition=origin+direction*travel;
      float dist=density(samplePosition);
      glow+=exp(-12.0*abs(dist))*(.017+.014*uEnergy);
      if(abs(dist)<.008) {
         hit=1.0;
         float3 e=float3(.012,0,0);
         float3 n=normalize(float3(
            density(samplePosition+e.xyy)-density(samplePosition-e.xyy),
            density(samplePosition+e.yxy)-density(samplePosition-e.yxy),
            density(samplePosition+e.yyx)-density(samplePosition-e.yyx)));
         float diffuse=max(0.0,dot(n,normalize(float3(-.5,.7,.9))));
         float fresnel=pow(1.0-max(0.0,dot(n,-direction)),2.5);
         surface=spectrum(uTime*.04+samplePosition.x*.07)*(.25+.8*diffuse)+
            float3(.2,.8,1.0)*fresnel*2.0;
         break;
      }
      travel+=max(.018,abs(dist)*.75);
      if(travel>13.0) break;
   }
   color+=glow*spectrum(.25+uTime*.06)*1.9+surface*hit;
   float2 q=uv;
   float2 tiles=floor(q*55.0);
   float flicker=hash(tiles);
   float star=step(.992,flicker)*pow(
      max(0.0,1.0-length(frac(q*55.0)-.5)*2.0),8.0);
   color+=star*float3(.28,.72,1.0);
   // True procedural orbital trails and shock ring in screen space.
   [unroll] for(int j=0;j<12;j++) {
      float angle=uTime*(.17+.018*j)+j*6.28318/12.0;
      float2 pos=float2(cos(angle),sin(angle))*(.48+.07*sin(j*2.7));
      float d=length(uv-pos);
      color+=spectrum(j*.083+uTime*.03)*(.006/(.004+d*d));
   }
   float age=uTime-uShockTime;
   if(age>=0.0 && age<2.0) {
      float ringRadius=age*.85;
      float ring=exp(-220.0*pow(length(uv-uPointer)-ringRadius,2.0));
      color+=float3(.24,.85,1.2)*ring*(2.0-age)*uEnergy;
   }
   float grid=0.0;
   float2 g=abs(frac((uv+float2(0,uTime*.03))*18.0)-.5);
   grid=(1.0-smoothstep(.012,.024,min(g.x,g.y)))*.025;
   color+=float3(.01,.16,.22)*grid;
   float vignette=1.0-.62*smoothstep(.3,1.3,length(uv));
   color*=vignette;
   color=1.0-exp(-color*1.25);
   return float4(pow(saturate(color),1.0/2.2),1.0);
}
