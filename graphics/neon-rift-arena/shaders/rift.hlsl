// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Original procedural Direct3D 12 shader. No external textures or assets.
cbuffer ArenaState : register(b0) {
   float uTime;
   float uEnergy;
   float2 uPointer;
   float2 uResolution;
   float uShockTime;
   float uDetail;
   float4 uBodies[12]; // xyz Jolt rigid body position, w collision radius
   float4 uCameraAngles; // yaw, pitch, distance, unused
   float4 uCameraTarget; // xyz target, unused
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
   // The visible central sphere coincides with Jolt's fixed physical
   // core at the world origin; no independently animated collision mesh.
   float knot=length(p)-.52;
   return min(torus+ribs,knot);
}
float4 PSMain(VertexOut input):SV_Target {
   float2 uv=(input.uv-0.5)*float2(uResolution.x/max(1.0,uResolution.y),1.0);
   float yaw=uCameraAngles.x;
   float pitch=uCameraAngles.y;
   float sy=sin(yaw),cy=cos(yaw);
   float sp=sin(pitch),cp=cos(pitch);
   float3 outward=float3(cp*sy,sp,cp*cy);
   float3 right=float3(cy,0.0,-sy);
   float3 up=float3(-sp*sy,cp,-sp*cy);
   float3 forward=-outward;
   float3 origin=uCameraTarget.xyz+uCameraAngles.z*outward;
   float3 direction=normalize(right*uv.x+up*uv.y+forward*1.7);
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
   // Exact analytic ray/sphere contacts against the current Jolt transforms.
   // These are the same 12 bodies used for CPU collision/picking, not
   // procedurally invented satellites with independent trajectories.
   float nearest=1000.0;
   float3 orbColor=0.0;
   float3 nearestPosition=0.0;
   [unroll] for(int j=0;j<12;j++) {
      float4 body=uBodies[j];
      float3 delta=body.xyz-origin;
      float along=dot(delta,direction);
      float squared=dot(delta,delta)-along*along;
      float radius=body.w;
      if(along>0.0 && squared<radius*radius) {
         float t=along-sqrt(max(0.0,radius*radius-squared));
         if(t>0.0 && t<nearest) {
            nearest=t;
            float3 contact=origin+direction*t;
            float3 normal=normalize(contact-body.xyz);
            float diffuse=max(.12,dot(normal,normalize(float3(-.5,.8,1.0))));
            float fresnel=pow(1.0-max(0.0,dot(normal,-direction)),2.0);
            float selected=abs(uDetail-(float(j)+1.0))<.5?1.0:0.0;
            float contactFlash=abs(uCameraAngles.w-(float(j)+1.0))<.5?
               uCameraTarget.w:0.0;
            orbColor=spectrum(float(j)/12.0+uTime*.035)*
               (.35+diffuse*1.4+fresnel*2.1)+
               selected*float3(.9,.85,.28)*2.5+
               contactFlash*float3(1.6,.50,.07)*3.4;
         }
      }
      float3 relative=body.xyz-origin;
      float projectedDepth=dot(relative,forward);
      float2 projected=float2(dot(relative,right),dot(relative,up))*
         (1.7/max(.05,projectedDepth));
      float halo=projectedDepth>0.0?
         exp(-250.0*dot(uv-projected,uv-projected)):0.0;
      float contactHalo=abs(uCameraAngles.w-(float(j)+1.0))<.5?
         uCameraTarget.w:0.0;
      color+=spectrum(float(j)/12.0+uTime*.035)*halo*.2+
         float3(1.0,.34,.05)*halo*contactHalo*1.5;
   }
   // Whichever surface is closer to the camera determines the final
   // opaque shading. Additive halo remains visible beyond contacts.
   if(nearest<travel || hit<.5)
      if(nearest<1000.0) color+=orbColor;
   float2 q=uv;
   float2 tiles=floor(q*55.0);
   float flicker=hash(tiles);
   float star=step(.992,flicker)*pow(
      max(0.0,1.0-length(frac(q*55.0)-.5)*2.0),8.0);
   color+=star*float3(.28,.72,1.0);
   // Collision spheres now come from Jolt and never use fake orbits.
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
