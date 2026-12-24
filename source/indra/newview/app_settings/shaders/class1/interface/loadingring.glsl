// SPDX-License-Identifier: LGPL-2.1-only
// The Aelo loading ring: a glowing ring with glitches round an avatar that is
// still loading, a dark glass body in its place, and the burst it ends in.
// Ported from the approved mockup, design/avatar-loading-2026/index.html, and
// kept in its words so the two can be compared line by line.
//
// One file for every part. RING_KIND picks the part, and the viewer says which
// stage it is compiling (VERTEX_SHADER or FRAGMENT_SHADER). The file also
// compiles as WebGL 2, which is how the mockup page checks it.
// Lengths are the mockup figure's metres: the avatar stands at the origin,
// faces +X and is 2.07 tall. llaeloloadingring.cpp sets that frame up.

#define KIND_STRIP 1    // the ring itself
#define KIND_VEIL 2     // light that hangs above and below it
#define KIND_BITS 3     // blocks, dust, and the pieces it breaks into
#define KIND_SKINNED 4  // glass and bright edge on rigged shapes
#define KIND_RIGID 5    // the same on unrigged worn shapes
#define KIND_LAMP 6     // the ring's light on what stands near it
#define KIND_DEPTH 7    // the scene's depth, copied under the ring
#define KIND_DOWN 8     // glow, on the way down
#define KIND_UP 9       // glow, on the way up
#define KIND_MEASURE 10 // how bright the place is
#define KIND_LAST 11    // onto the finished picture
#define RING_JOINTS 110

const float PI=3.14159265,TAU=6.2831853;
uniform vec3 uEye;uniform float uT,uBurst,uSeed;
uniform vec3 uA,uB,uHot,uC1,uC2;
uniform vec4 uRc[5];uniform vec3 uRu[5],uRv[5],uRn[5];uniform vec4 uRh[5]; // centre+radius, axes, (head angle, spin, light, strength)
float uDay=0.;   // 0 in the dark to 1 in daylight; read from lightMap by the parts that need it
float h11(float p){p=fract(p*.1031);p*=p+33.33;p*=p+p;return fract(p);}
float h21(vec2 p){vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
float h31(vec3 p){p=fract(p*.1031);p+=dot(p,p.zyx+31.32);return fract((p.x+p.y)*p.z);}
vec3 h13(float p){vec3 q=fract(vec3(p)*vec3(.1031,.1030,.0973));q+=dot(q,q.yzx+33.33);return fract((q.xxy+q.yzz)*q.zyx);}
float vn(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h21(i),h21(i+vec2(1,0)),f.x),mix(h21(i+vec2(0,1)),h21(i+vec2(1,1)),f.x),f.y);}
float fbm(vec2 p){return vn(p)*.55+vn(p*2.1+7.)*.28+vn(p*4.3+19.)*.17;}
// How bright the ring is at an angle: a head that sweeps round with a long tail, and a smaller one opposite.
float prof(float a,vec4 h){float d=fract((h.x-a)*h.y/TAU);return .36+1.75*exp(-d*5.5)+.50*exp(-fract(d+.5)*8.);}
// Its colour: the first one behind the head, turning into the second along the tail.
vec3 tint(float a,vec4 h){float d=fract((h.x-a)*h.y/TAU);return mix(uA,uB,smoothstep(.30,.62,d)*smoothstep(1.,.88,d));}
// The picture is a little darker by day, so the ring keeps its colour.
float expo(){return mix(1.12,.74,uDay);}
// Some hair and clothes come with no direction of their own, or one that can't be read back. They take the other one.
vec3 way(vec3 v,vec3 other){float d=dot(v,v);return d>1e-12&&d<1e12?v*inversesqrt(d):other;}
// What leaves a part is always a real amount of light. One pixel that is no number would go black and set the glow round it alight.
float whole(float x,float most){return x>0.&&x<6e4?min(x,most):0.;}
vec4 whole(vec4 c){return vec4(whole(c.r,400.),whole(c.g,400.),whole(c.b,400.),whole(c.a,1.));}

#if RING_KIND == KIND_SKINNED || RING_KIND == KIND_RIGID || RING_KIND == KIND_LAMP
// The light of the place, as the mockup had it: night, and day.
uniform vec3 uKeyDir;
uniform int uLamps;
vec3 keyC(){return mix(vec3(1.42,1.22,1.08),vec3(3.1,2.85,2.5),uDay);}
vec3 skyUp(){return mix(vec3(.125,.135,.215),vec3(.62,.74,.95),uDay);}
vec3 skyDn(){return mix(vec3(.066,.056,.068),vec3(.34,.32,.29),uDay);}
float ggx(vec3 n,vec3 v,vec3 l,float r){vec3 h=normalize(v+l);float nh=max(dot(n,h),0.),nl=max(dot(n,l),0.),nv=max(dot(n,v),.07),a2=r*r*r*r,d=nh*nh*(a2-1.)+1.,k=(r+1.)*(r+1.)*.125;return a2/(PI*d*d)*.25*nl/((nl*(1.-k)+k)*(nv*(1.-k)+k));}
// The ring as a lamp: spread light from points all round it, and one highlight from the place on it that mirrors into the eye.
vec3 ringDiffuse(vec3 p,vec3 n,float wrap){vec3 s=vec3(0);
  for(int i=0;i<uLamps;i++){float I=uRh[i].z;if(I<.002)continue;vec4 C=uRc[i];vec3 e=vec3(0);float m=0.;
    for(int k=0;k<8;k++){float a=(float(k)+.5)*TAU/8.;vec3 l=C.xyz+C.w*(cos(a)*uRu[i]+sin(a)*uRv[i])-p;float r2=dot(l,l)+.012,w=prof(a,uRh[i]);l*=inversesqrt(r2);float c=max((dot(n,l)+wrap)/(1.+wrap),0.)/r2;e+=tint(a,uRh[i])*w*c;m+=max(w-.9,0.)*c;}
    s+=(e+uHot*m*.30)*I/8.;}
  return s;}
vec3 ringSpec(vec3 p,vec3 n,vec3 v,float rough){vec3 s=vec3(0),R=reflect(-v,n);
  for(int i=0;i<uLamps;i++){float I=uRh[i].z;if(I<.002)continue;vec4 C=uRc[i];vec3 N=uRn[i];float dn=dot(R,N);dn=abs(dn)<.04?(dn<0.?-.04:.04):dn;float t=dot(C.xyz-p,N)/dn;vec3 q=p+R*(t>0.?min(t,3.):.7)-C.xyz;q-=N*dot(q,N);q=normalize(q+1e-4*uRu[i]);float a=atan(dot(q,uRv[i]),dot(q,uRu[i]));vec3 l=C.xyz+C.w*q-p;float r2=dot(l,l)+.02;l*=inversesqrt(r2);s+=(tint(a,uRh[i])*.95+uHot*.22)*I*prof(a,uRh[i])*ggx(n,v,l,rough)/r2;}
  return s;}
// Where the real avatar is there already: it appears from the middle outwards. The same shape is in globalF.glsl (aeloShowClip), which hides the rest of it.
uniform vec4 uShow;      // height it appears from, how far it has got, unused, share of slices that flash early
uniform float uShowAll;
float shown(vec3 p){if(uShowAll>.5)return 1.;float s=uShow.y-abs(p.z-uShow.x)-h31(floor(p/.0125))*.055;if(uShow.w>0.&&s<0.){float k=floor(p.z*15.+uSeed*.37);if(h21(vec2(k,uSeed))<uShow.w)s=9.;}return s;}
vec3 env(vec3 r,float rough){float up=smoothstep(-.25,.85,r.z);vec3 c=mix(skyDn(),skyUp(),up);float k=max(dot(r,uKeyDir),0.);c+=keyC()*(.55*pow(k,mix(90.,5.,rough))+.10*pow(k,3.));float z=(r.z-.05)/(.10+.25*rough),a=atan(r.y,r.x);c+=mix(vec3(.60,.34,.24)*(.55+.45*sin(a*3.+1.)),vec3(.5,.55,.6),uDay)*exp(-z*z)*.22;return c;}
#endif

#if RING_KIND == KIND_STRIP
// The ring itself: a strip that always faces the eye. Four copies each: the ring, two colour ghosts, a thin broken line.
uniform float uBreak,uDraw;   // seconds since it broke (below 0: whole), how much of it is drawn
#ifdef VERTEX_SHADER
uniform mat4 uVP;out vec2 q;out float sm;flat out float sf;flat out int L;flat out int R;out float gone,wide,piece;
vec3 tear(float a,float r,float l){float sec=floor(a/TAU*36.),h=h21(vec2(sec+r*41.,uSeed));float on=step(1.-.42*uBurst,h);vec3 v=(h13(sec*7.1+uSeed+r*3.)-.5);return on*v*vec3(.10,.13,.05);}
vec3 fling(float a,float r,out float went){went=0.;if(uBreak<0.)return vec3(0);float sec=floor(a/TAU*48.);vec3 h=h13(sec*3.7+r*91.);float t=max(uBreak-h.z*.05,0.),e=(1.-exp(-t*4.2))/4.2;went=t;return vec3(.55+1.5*h.x,(h.y-.38)*1.5,1.2*h.z)*e;}
void main(){L=gl_InstanceID%4;R=gl_InstanceID/4;float a=float(gl_VertexID>>1)/720.*TAU,sd=float(gl_VertexID&1)*2.-1.;
  q=vec2(0);sm=0.;sf=0.;gone=0.;wide=0.;piece=0.;
  if(uRh[R].w<.002){gl_Position=vec4(0.,0.,-2.,1.);return;}
  vec4 C=uRc[R];vec3 g=tear(a+1e-4,float(R),float(L)),f=fling(a+1e-4,float(R),gone);float sp=L==1?1.:L==2?-1.:0.,am=.0045+.028*uBurst;sm=sf=floor((a+1e-4)/TAU*48.);
  float rad=C.w+g.x+f.x+sp*am*.6+(L==3?.043:0.),ang=a+sp*am*.9+g.z+f.z*.25;vec3 er=cos(ang)*uRu[R]+sin(ang)*uRv[R],T=-sin(ang)*uRu[R]+cos(ang)*uRv[R];
  vec3 P=C.xyz+er*rad+uRn[R]*(g.y+f.y+sp*am*.55);piece=((a+1e-4)/TAU*48.-sf-.5)*2.;
  if(uBreak>=0.){float along=piece*TAU/96.*C.w,phi=(h11(sf*1.9+float(R)*7.)-.5)*9.*gone;vec3 up=normalize(uRn[R]+er*(h11(sf*3.3)-.5)*2.);up=normalize(up-T*dot(up,T));P+=T*along*(cos(phi)-1.)+up*along*sin(phi);T=normalize(T*cos(phi)+up*sin(phi));}
  vec3 S=cross(T,normalize(uEye-P));S/=max(length(S),.12);wide=L==3?.010:.036;P+=S*sd*wide;q=vec2(a,sd);gl_Position=uVP*vec4(P,1);}
#else
in vec2 q;in float sm;flat in float sf;flat in int L;flat in int R;in float gone,wide,piece;uniform sampler2D lightMap;uniform int uWho;out vec4 frag_color;
void main(){uDay=texelFetch(lightMap,ivec2(uWho,0),0).r;
  if(abs(sm-sf)>.001&&(uBreak>=0.||uBurst>.01))discard;
  float a=q.x,d=abs(q.y)*wide,px=fwidth(q.y)*wide,I0=prof(a,uRh[R]),I=I0*uRh[R].w;vec3 tn=tint(a,uRh[R]);float head=fract((uRh[R].x-a)*uRh[R].y/TAU);if(head>uDraw)discard;
  I*=.80+.40*vn(vec2(a*34.-uT*7.,float(R)*9.))+.35*step(.965,h21(vec2(floor(a*90.),floor(uT*14.))));
  float ends=1.;if(uBreak>=0.){float cut=1.-gone*(1.1+1.6*h11(sf*5.1));if(abs(piece)>cut)discard;ends=mix(1.,smoothstep(cut,cut-.55,abs(piece)),smoothstep(0.,.10,gone));I*=exp(-gone*4.6)*(1.+1.2*exp(-gone*22.))*step(h21(vec2(sf,floor(gone*26.))),1.25-gone*1.4);}
  vec3 c;
  if(L==0){float k0=mix(.0030,.0046,uDay),s=max(k0,px*.72),core=exp(-d*d/(2.*s*s))*(k0/s),glow=exp(-d/.0062);float edge=1.-smoothstep(.65,1.,abs(q.y)),hot=smoothstep(.45,1.75,I0);c=mix(tn*(3.0+2.0*I)+.25*I,uHot*15.*I,hot*hot)*core*min(uRh[R].w*1.2+I*.2,2.)+tn*(glow*3.9+exp(-d/.016)*1.05)*(.25+I)*edge*min(uRh[R].w,1.4)*ends;}
  else if(L<3){float s=max(.0024,px*.72);c=(L==1?uC1:uC2)*exp(-d*d/(2.*s*s))*(.0024/s)*(1.3+8.*uBurst)*(.3+I*.7);}
  else{float x=fract(a/TAU*1.+uT*.055*uRh[R].y),s=max(.0011,px*.7),seg=0.;seg+=step(.02,x)*step(x,.21)+step(.27,x)*step(x,.30)+step(.33,x)*step(x,.345)+step(.46,x)*step(x,.71)+step(.735,x)*step(x,.75)+step(.80,x)*step(x,.93);float tick=step(.5,fract(a/TAU*180.))*step(.46,x)*step(x,.60);seg-=tick*.85;c=mix(tn,uHot,.30)*exp(-d*d/(2.*s*s))*(.0011/s)*9.5*max(seg,0.)*uRh[R].w;}
  // By day it covers what is behind it, so the colour holds.
  float l=max(c.r,max(c.g,c.b)),k=min(l*.62,1.);vec3 cd=mix(pow(tn,vec3(1.35))*2.3,vec3(3.4),smoothstep(1.6,6.,l)*.80)*k;c=mix(c,cd,uDay);l=mix(l,k*1.5,uDay);
  frag_color=whole(vec4(c*expo(),uDay*min(l,.96)));}
#endif
#endif

#if RING_KIND == KIND_VEIL
uniform float uDraw,uGo;
#ifdef VERTEX_SHADER
uniform mat4 uVP;out vec3 q;out vec3 w;flat out int R;out float face,mist;
void main(){R=gl_InstanceID;float a=float(gl_VertexID>>1)/480.*TAU,y=float(gl_VertexID&1)*2.-1.;vec4 C=uRc[R];vec3 er=cos(a)*uRu[R]+sin(a)*uRv[R];w=C.xyz+er*C.w+uRn[R]*y*.46;q=vec3(a,y*.46,0);face=dot(normalize(uEye-w),er);mist=.45+.95*fbm(vec2(a*5.2+uT*.35,uT*.6+float(R)*5.));
  if(uRh[R].w<.002){gl_Position=vec4(0.,0.,-2.,1.);return;}
  gl_Position=uVP*vec4(w,1);}
#else
in vec3 q;in vec3 w;flat in int R;in float face,mist;uniform sampler2D lightMap;uniform int uWho;out vec4 frag_color;
void main(){uDay=texelFetch(lightMap,ivec2(uWho,0),0).r;
  if(w.z<.004)discard;float a=q.x,y=q.y,I=prof(a,uRh[R])*uRh[R].w*smoothstep(.0,.80,abs(face));vec3 tn=tint(a,uRh[R]);float head=fract((uRh[R].x-a)*uRh[R].y/TAU);if(head>uDraw)discard;
  float trail=y*uGo<0.?1.+min(abs(uGo)*1.1,1.6):max(1.-abs(uGo)*.55,.35),ay=abs(y)/trail;
  float soft=exp(-ay/.055)*.62+exp(-ay/.16)*.16;soft*=mist;
  float K=300.,x=a/TAU*K,c=floor(x),fx=fract(x),fw=fwidth(x),h=h21(vec2(c,float(R)+1.)),b=uT*(5.+6.*h)+h*40.,l=mix(h21(vec2(c,floor(b))),h21(vec2(c,floor(b)+1.)),smoothstep(0.,1.,fract(b)));
  float len=.020+.21*l*l*l+.05*uBurst*h,bar=exp(-ay/len)*smoothstep(0.,fw+.05,fx-.16)*smoothstep(0.,fw+.05,.84-fx)*step(.42,h);bar*=mix(1.,.5,smoothstep(.5,1.6,fw));
  float cy=.0105,sp=(.10+.26*h)*sign(y),iy=floor((y-uT*sp)/cy),on=step(.90,h21(vec2(c*1.7+iy*13.1,float(R)+3.)))*step(.55,h21(vec2(c,7.)));float cell=on*exp(-ay/.115)*smoothstep(0.,.22,fx-.10)*smoothstep(0.,.22,.90-fx);
  vec3 o=tn*soft*1.30+tn*bar*.95+mix(tn,uHot,.50)*cell*1.15;o*=I*mix(.42,1.,smoothstep(.35,-.35,face))*smoothstep(.46,.20,abs(y));
  float m=max(o.r,max(o.g,o.b));vec3 od=mix(o,pow(tn,vec3(1.35))*1.5*min(m*1.5,1.),.75);o=mix(o,od,uDay);m*=mix(1.,2.2,uDay);
  frag_color=whole(vec4(o*expo(),uDay*min(m,.72)));}
#endif
#endif

#if RING_KIND == KIND_BITS
// Small blocks that jump about near the ring; dust that lights up as it passes; the pieces it breaks into.
#ifdef VERTEX_SHADER
uniform mat4 uVP;uniform int uKind;uniform float uBreak,uNum,uDust,uTall;uniform vec3 uRight,uUp;out vec2 q;out vec3 c;flat out float shape;
void hide(){gl_Position=vec4(0.,0.,-2.,1.);}
void main(){vec2 k=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;q=k;c=vec3(0);shape=0.;float id=float(gl_InstanceID);int R=int(mod(id,uNum));vec4 C=uRc[R];float I=uRh[R].w;
  if(uKind==0){ // blocks
    float slot=floor(uT*(9.+5.*h11(id))+h11(id+.5)*9.);vec3 h=h13(id*1.31+slot*17.7),g=h13(id*2.7+slot*5.3+90.);if(h.x>.075+.62*uBurst||I<.05){hide();return;}
    float a=floor(h.y*72.)/72.*TAU,y=(h.z-.5)*(.10+.24*uBurst),rad=C.w+(g.x-.5)*(.05+.09*uBurst);vec3 er=cos(a)*uRu[R]+sin(a)*uRv[R],T=-sin(a)*uRu[R]+cos(a)*uRv[R];vec2 sz=vec2(mix(.006,.075,g.y*g.y),mix(.0018,.0085,g.z*g.z));
    vec3 P=C.xyz+er*rad+uRn[R]*y+T*k.x*sz.x+uRn[R]*k.y*sz.y;float z=h11(id+slot*3.1);c=(z<.48?mix(uA,uHot,.3):z<.66?uHot*.8:z<.83?uC1:uC2)*mix(2.,6.5,g.x)*min(I,1.4);gl_Position=uVP*vec4(P,1);return;}
  if(uKind==1){ // dust
    vec3 h=h13(id*1.7+3.),g=h13(id*2.9+77.);float z=fract(h.z+uT*(.018+.05*g.x))*2.25,a=h.x*TAU+uT*(.10+.16*g.y)*(g.z>.5?1.:-1.),rad=mix(.30,.86,sqrt(h.y))+.03*sin(uT*.8+h.x*30.);vec3 P=vec3(cos(a)*rad,sin(a)*rad-.045,z*uTall);
    float l=0.;for(int i=0;i<5;i++){vec3 d=P-uRc[i].xyz;float n=dot(d,uRn[i]);l+=exp(-n*n/.016)*uRh[i].w;}float tw=.5+.5*sin(uT*(2.+5.*g.z)+h.y*40.);float s=mix(.0011,.0027,g.y*g.y)*(1.+.5*min(l,1.5));c=mix(uA,uHot,.4+.4*g.x)*(l*5.5*tw+.10*tw)*smoothstep(0.,.12,z)*smoothstep(2.25,1.9,z);c*=uDust;shape=1.;P+=(uRight*k.x+uUp*k.y)*s*2.2;gl_Position=uVP*vec4(P,1);return;}
  // pieces of the broken ring
  vec3 h=h13(id*1.13+11.),g=h13(id*2.21+53.),e=h13(id*3.37+131.);float a=h.x*TAU,wait=fract((uRh[R].x-a)*uRh[R].y/TAU);wait=min(wait,1.-wait)*.16+e.x*.05;float t=uBreak-wait;float life=mix(.55,2.05,g.x*g.x*.7+.3*g.y);if(t<0.||t>life){hide();return;}
  vec3 er=cos(a)*uRu[R]+sin(a)*uRv[R],T=(-sin(a)*uRu[R]+cos(a)*uRv[R])*uRh[R].y,N=uRn[R];bool spark=e.y>.60,pix=!spark&&e.y>.36;float drag=mix(1.7,3.6,g.z),m=(1.-exp(-t*drag))/drag,fast=spark?1.55:1.;
  vec3 v=er*mix(.25,1.55,h.y*h.y)*fast+T*mix(.35,1.75,h.z)*fast+N*(g.x-.40)*1.35*fast;vec3 P=uRc[R].xyz+er*(uRc[R].w+(e.z-.5)*.02)+N*(g.y-.5)*.02+v*m;float tt=t*1.3;
  P+=.085*t*vec3(sin(P.y*5.3+tt*2.+h.x*4.),sin(P.z*4.7+tt*1.7+2.),sin(P.x*5.9+tt*1.4+4.))+vec3(0,0,.16)*t*t*(g.z-.25);if(P.z<.004){P.z=.004+.02*g.x;}
  float f=1.-t/life,hot=exp(-t*10.);vec3 vel=normalize(v*exp(-t*drag)+vec3(0,0,.05));vec3 V=normalize(uEye-P);
  if(spark){float len=min(length(v)*exp(-t*drag)*.022+.0016,.05);vec3 S=normalize(cross(vel,V));P+=vel*k.x*len+S*k.y*.0014*(1.+f);c=mix(mix(uA,uB,step(.55,h.z)*.95),uHot,.10+.75*hot)*(2.7*f*f+10.*hot)*(.6+.4*sin(t*40.+h.x*50.));shape=1.;}
  else{float spin=t*mix(3.,15.,g.x)*(e.x>.5?1.:-1.)*exp(-t*.5);vec3 ax=normalize(e-.5+.01),u=mix(T,normalize(cross(ax,er)),smoothstep(0.,.35,t));vec3 X=u*cos(spin)+cross(ax,u)*sin(spin)+ax*dot(ax,u)*(1.-cos(spin));X=normalize(X);vec3 Y=normalize(cross(ax,X));
    vec2 sz=pix?vec2(mix(.0022,.0052,g.y)):vec2(mix(.007,.030,g.y*g.y*g.y+.1*h.y),mix(.0011,.0030,g.z));sz*=smoothstep(0.,.35,f);P+=X*k.x*sz.x+Y*k.y*sz.y;float gl=abs(dot(normalize(cross(X,Y)),normalize(V+vec3(.3,.2,.6))));gl=.30+2.3*pow(gl,9.);
    float blink=step(h11(id+floor(t*22.)),f*1.7+.15);c=mix(mix(uA,uB,step(.55,h.z)*.95),uHot,.10+.7*hot)*(3.0*f*gl+9.*hot)*blink;if(pix&&g.z>.7)c=(g.z>.85?uC1:uC2)*3.*f*blink;}
  gl_Position=uVP*vec4(P,1);}
#else
in vec2 q;in vec3 c;flat in float shape;uniform sampler2D lightMap;uniform int uWho;out vec4 frag_color;
void main(){uDay=texelFetch(lightMap,ivec2(uWho,0),0).r;
  float m=1.;if(shape>.5){float r=length(q);m=exp(-r*r*3.6)*smoothstep(1.,.7,r);}else{vec2 f=fwidth(q),e=smoothstep(vec2(1),1.-min(f*1.5,vec2(.9)),abs(q));m=e.x*e.y;}vec3 o=c*m;float l=max(o.r,max(o.g,o.b));
  float k=min(l*.7,1.);vec3 n=c/max(max(c.r,max(c.g,c.b)),1e-3);o=mix(o,mix(o,n*n*1.7*k,.72),uDay);l=mix(l,k*1.4,uDay);
  frag_color=whole(vec4(o*expo(),uDay*min(l,.92)));}
#endif
#endif

#if RING_KIND == KIND_SKINNED || RING_KIND == KIND_RIGID
// The body as dark glass while it loads, and the slices a glitch pushes aside.
// uPass: 0 depth only, 1 glass, 2 a colour copy beside it, 3 the bright edge skin appears from.
uniform vec3 uCut[7];
uniform int uPass,uSlab; // slab 0 is the body, the others are slices of it pushed aside
#ifdef VERTEX_SHADER
in vec3 position;in vec3 normal;in vec2 texcoord0;
uniform mat4 uVP,uLocal;   // to the screen; from the region to the figure's own metres
uniform vec3 uSide;uniform float uSplit,uShade;
#if RING_KIND == KIND_SKINNED
in vec4 weight4;uniform mat3x4 matrixPalette[RING_JOINTS];
mat4 placed(){vec4 k=fract(weight4),index=clamp(floor(weight4),vec4(0.),vec4(float(RING_JOINTS-1)));k*=1./(k.x+k.y+k.z+k.w);int i1=int(index.x),i2=int(index.y),i3=int(index.z),i4=int(index.w);
  mat3 m=mat3(matrixPalette[i1])*k.x+mat3(matrixPalette[i2])*k.y+mat3(matrixPalette[i3])*k.z+mat3(matrixPalette[i4])*k.w;
  vec3 at=vec3(matrixPalette[i1][0].w,matrixPalette[i1][1].w,matrixPalette[i1][2].w)*k.x+vec3(matrixPalette[i2][0].w,matrixPalette[i2][1].w,matrixPalette[i2][2].w)*k.y+vec3(matrixPalette[i3][0].w,matrixPalette[i3][1].w,matrixPalette[i3][2].w)*k.z+vec3(matrixPalette[i4][0].w,matrixPalette[i4][1].w,matrixPalette[i4][2].w)*k.w;
  return mat4(vec4(m[0],0.),vec4(m[1],0.),vec4(m[2],0.),vec4(at,1.));}
#else
uniform mat4 uModel;
mat4 placed(){return uModel;}
#endif
invariant gl_Position;centroid out vec3 w,n,ring;centroid out float ao;centroid out vec2 t;   // centroid: never read past the edge of a sliver
void main(){mat4 M=uLocal*placed();w=(M*vec4(position,1.)).xyz;n=way(mat3(M)*normal,vec3(0));t=texcoord0;ao=mix(1.,texcoord0.x,uShade);ring=vec3(0);
  vec3 c=uSlab>0?uCut[uSlab-1]:vec3(0);
  if(uSlab>0&&(w.z<c.x-.12||w.z>c.y+.12)){gl_Position=vec4(0.,0.,-2.,1.);return;}
  if(uPass==1)ring=ringDiffuse(w,n,.35);
  gl_Position=uVP*vec4(w+uSide*(c.z+uSplit*(.35+4.*abs(c.z))),1);}
#else
centroid in vec3 w,n,ring;centroid in float ao;centroid in vec2 t;
uniform float uTop,uOnly,uMask,uEdge;uniform vec3 uTint;uniform sampler2D lightMap,diffuseMap;uniform int uWho;out vec4 frag_color;
void main(){uDay=texelFetch(lightMap,ivec2(uWho,0),0).r;
  float see=uMask>.5?texture(diffuseMap,t).a:1.;if(see<.12)discard;   // hair and lace keep their own outline
  vec3 V=normalize(uEye-w),N=way(n,V);if(dot(N,V)<0.)N=-N;float nv=clamp(dot(N,V),0.,1.);
  float torn=0.;if(uSlab>0){vec3 k=uCut[uSlab-1];float e=min(w.z-k.x,k.y-w.z);if(e<0.)discard;torn=exp(-e/.0022);}else if(uBurst>.01)for(int i=0;i<7;i++)if(w.z>uCut[i].x&&w.z<uCut[i].y)discard;
  float s=shown(w);
  if(uPass==3){if(s<0.||s>8.||uSlab>0)discard;float cell=h31(floor(w/.0125)+7.),g=exp(-s*17.)*uEdge;frag_color=vec4((mix(uA,uB,step(.70,cell))*g*(.5+1.7*cell)+uHot*pow(g,5.)*3.2*cell)*expo(),g*.42)*see;frag_color=whole(frag_color);return;}   // skin that is there already: small bright cells that cool down
  if(s>0.)discard;
  float up=uTop-w.z-h31(floor(w/.0125))*.05;if(up<0.)discard;
  if(uPass==0){frag_color=vec4(0);return;}
  float F=pow(1.-nv,2.3);
  float by=0.,close=0.;for(int i=0;i<uLamps;i++){float d=dot(w-uRc[i].xyz,uRn[i]);by+=exp(-d*d/.030)*uRh[i].w;close+=exp(-d*d/.080);}by=min(by,1.6);vec2 hip=vec2(w.y+.02,w.z-.95)*vec2(6.5,6.);close=min(close,1.)*ao*ao*(1.-.9*exp(-dot(hip,hip)));   // glass folds here would catch the ring in odd shapes
  float q=w.z/.0185-uT*.9,fw=fwidth(q),ln=smoothstep(.17+fw,.10,abs(fract(q)-.5))*smoothstep(1.1,.45,fw);
  float wisp=0.;if(uPass==1){wisp=fbm(vec2(atan(w.y+.04,w.x)*2.6,w.z*3.1-uT*.42));wisp=smoothstep(.42,.80,wisp);}
  vec3 c=vec3(.0065,.0068,.0150)*(.4+.6*ao)+uA*(.017+.024*ao+uDay*(.10+.12*ao))+mix(uA,uHot,.5)*torn*1.6;
  c+=uA*F*.95+mix(uB,uHot,.25)*pow(1.-nv,5.)*.55;                                          // lit rim
  c+=uA*wisp*(.075+.34*by)*(1.-F*.5)+mix(uA,uHot,.35)*ln*(.022+.42*by);                     // light inside the glass
  if(uPass==1){
    vec3 hit=(ring*(.050+.03*ao)+ringSpec(w,N,V,.40)*.24*close)*(1.+.5*uDay);c+=hit*1.35/(1.+.80*max(hit.r,max(hit.g,hit.b)));  // the ring in the glass
    c+=env(reflect(-V,N),.12)*(.05+.95*pow(1.-nv,5.))*.55+keyC()*ggx(N,V,uKeyDir,.20)*.045;}
  float e=exp(-up*16.)*step(uTop,2.2)+exp(s*24.)*step(.0,uShow.y);c+=uHot*e*e*1.5+mix(uA,uB,h31(floor(w/.0125)+5.)*.6)*e*1.3;
  float al=mix(.66,.97,F);if(uOnly>.5)al=.98;
  frag_color=vec4(c*uTint*expo(),al*max(uTint.x,max(uTint.y,uTint.z)))*see;if(uTint!=vec3(1))frag_color.a=0.;frag_color=whole(frag_color);}
#endif
#endif

#if RING_KIND >= KIND_LAMP
#ifdef VERTEX_SHADER
in vec3 position;out vec2 uv;
void main(){uv=position.xy*.5+.5;gl_Position=vec4(position.xy,0.,1.);}
#else
in vec2 uv;out vec4 frag_color;
#endif
#endif

#if RING_KIND == KIND_LAMP && defined(FRAGMENT_SHADER)
// What the ring lights: the ground and anything else near it, the ripple that runs out when it
// breaks, and on the real avatar the edge it appears from: small bright cells that cool down.
uniform sampler2D depthMap,normalMap,diffuseRect,specularRect,lightMap;uniform int uWho;
uniform mat4 uBack,uTurn;   // from the screen to the figure's metres; from the eye's directions to the figure's
uniform float uWave,uEdge,uReach;   // uReach: how far from its middle the avatar's own shapes go, squared
vec4 decodeNormal(vec4 norm);
void main(){uDay=texelFetch(lightMap,ivec2(uWho,0),0).r;
  float depth=texture(depthMap,uv).r;if(depth>=.999999)discard;
  vec4 h=uBack*vec4(uv*2.-1.,depth*2.-1.,1.);vec3 p=h.xyz/h.w;vec2 q=p.xy-vec2(0.,-.045);float q2=dot(q,q);if(q2>8.||p.z<-.8||p.z>3.4)discard;
  vec4 nm=texture(normalMap,uv);vec3 V=normalize(uEye-p),N=way(mat3(uTurn)*decodeNormal(nm).xyz,V);vec3 a=texture(diffuseRect,uv).rgb;vec4 sp=texture(specularRect,uv);float rough=sp.g;
  if(abs(nm.a-GBUFFER_FLAG_HAS_PBR)>=.1){a=pow(a,vec3(2.2));rough=1.-.75*sp.a;}
  float nv=clamp(dot(N,V),0.,1.),fade=smoothstep(8.,3.,q2),F=.04+.96*pow(1.-nv,5.)*.55*(1.-rough*.6);
  vec3 c=(a*ringDiffuse(p,N,.10)*1.5+ringSpec(p,N,V,max(rough*.86,.12))*F*3.2)*fade*(1.+.5*uDay);
  float d=length(q)-uWave*2.3;c+=(uA*1.1+uHot*.25)*exp(-d*d/(.0006+.004*uWave))*pow(1.-uWave,1.6)*step(.001,uWave)*.40*smoothstep(.55,.9,N.z)*exp(-p.z*p.z/.03);
  float cover=0.;
  if(q2<uReach&&p.z>-.06&&p.z<2.5&&!(p.z<.03&&N.z>.7)){float s=shown(p);
    if(s>8.)c+=uA*(.05+.16*pow(1.-nv,2.));
    else if(s>=0.&&uEdge>0.){float cell=h31(floor(p/.0125)+7.),e=exp(-s*17.)*uEdge;c+=mix(uA,uB,step(.70,cell))*e*(.5+1.7*cell)+uHot*pow(e,5.)*3.2*cell;cover=e*.42;}}
  frag_color=whole(vec4(c*expo(),cover));}
#endif

#if RING_KIND == KIND_DEPTH && defined(FRAGMENT_SHADER)
uniform sampler2D depthMap;
void main(){gl_FragDepth=texture(depthMap,uv).r;frag_color=vec4(0);}
#endif

#if RING_KIND == KIND_DOWN && defined(FRAGMENT_SHADER)
uniform sampler2D diffuseRect;uniform vec2 uPx;uniform float uFirst;
vec3 S(vec2 o){return min(whole(texture(diffuseRect,uv+o*uPx)).rgb,vec3(90));}float K(vec3 c){return uFirst>.5?1./(1.+max(c.r,max(c.g,c.b))*.35):1.;}
void main(){vec3 a=S(vec2(-2,2)),b=S(vec2(0,2)),c=S(vec2(2,2)),d=S(vec2(-2,0)),e=S(vec2(0)),f=S(vec2(2,0)),g=S(vec2(-2)),h=S(vec2(0,-2)),i=S(vec2(2,-2)),j=S(vec2(-1,1)),k=S(vec2(1)),l=S(vec2(-1)),m=S(vec2(1,-1));
  vec3 A=(j+k+l+m)*.25,B=(a+b+d+e)*.25,C=(b+c+e+f)*.25,D=(d+e+g+h)*.25,E=(e+f+h+i)*.25;float wa=K(A)*.5,wb=K(B)*.125,wc=K(C)*.125,wd=K(D)*.125,we=K(E)*.125;frag_color=vec4((A*wa+B*wb+C*wc+D*wd+E*we)/(wa+wb+wc+wd+we),1);}
#endif

#if RING_KIND == KIND_UP && defined(FRAGMENT_SHADER)
uniform sampler2D diffuseRect;uniform vec2 uPx;uniform float uGain;
void main(){vec3 s=texture(diffuseRect,uv).rgb*4.;s+=(texture(diffuseRect,uv+uPx*vec2(1,0)).rgb+texture(diffuseRect,uv-uPx*vec2(1,0)).rgb+texture(diffuseRect,uv+uPx*vec2(0,1)).rgb+texture(diffuseRect,uv-uPx*vec2(0,1)).rgb)*2.;s+=texture(diffuseRect,uv+uPx).rgb+texture(diffuseRect,uv-uPx).rgb+texture(diffuseRect,uv+uPx*vec2(1,-1)).rgb+texture(diffuseRect,uv+uPx*vec2(-1,1)).rgb;frag_color=vec4(s/16.*uGain,1);}
#endif

#if RING_KIND == KIND_MEASURE && defined(FRAGMENT_SHADER)
// How bright the finished picture is round one avatar. Kept in one small texel
// per avatar and eased from frame to frame, so nothing is ever read back.
uniform sampler2D diffuseRect;uniform vec4 uAt;uniform float uEase;   // middle and half size on screen; how much of the new value to take
void main(){float s=0.;for(int i=0;i<24;i++){vec3 h=h13(float(i)*1.7+3.);vec3 c=texture(diffuseRect,clamp(uAt.xy+(h.xy*2.-1.)*uAt.zw,vec2(.002),vec2(.998))).rgb;s+=dot(min(max(c,vec3(0)),vec3(4)),vec3(.2126,.7152,.0722));}
  float d=s>0.?smoothstep(.22,.50,s/24.):0.;frag_color=vec4(d,d,d,uEase);}
#endif

#if RING_KIND == KIND_LAST && defined(FRAGMENT_SHADER)
// The ring and its glow go onto the finished picture. The picture's own film
// curve is undone first and put back after, so the light adds up as light.
uniform sampler2D diffuseRect,specularRect,bloomMap,lightMap;   // the picture, the ring, its glow, how bright the place is
uniform vec4 uTear[4],uTearMore[4];uniform int uTears,uWho;   // a glitching ring: where it is on screen, metres across and up; its shapes and how strong
float glow=.1;
vec3 film(vec3 x){const mat3 a=mat3(.59719,.07600,.02840,.35458,.90834,.13383,.04823,.01566,.83777),b=mat3(1.60475,-.10208,-.00327,-.53108,1.10813,-.07276,-.07367,-.00605,1.07602);x=a*x;x=(x*(x+.0245786)-.000090537)/(x*(.983729*x+.4329510)+.238081);return clamp(b*x,0.,1.);}
vec3 unfilm(vec3 d){const mat3 ai=mat3(1.76474097,-.14702785,-.03633683,-.67577768,1.16025151,-.16243644,-.08896329,-.01322366,1.19877327),bi=mat3(.64303825,.05926869,.0059619,.31118675,.93143649,.06392902,.04577546,.00929492,.93011838);
  vec3 y=clamp(bi*d,0.,.985),A=.983729*y-1.,B=.4329510*y-.0245786,C=.238081*y+.000090537;return ai*((-B-sqrt(max(B*B-4.*A*C,0.)))/(2.*A));}
vec4 ring(vec2 p){vec4 l=whole(texture(specularRect,p));l.rgb+=whole(texture(bloomMap,p)).rgb*glow;return l;}
void main(){glow=mix(.100,.045,texelFetch(lightMap,ivec2(uWho,0),0).r);vec2 p=uv;float s=0.;
  for(int i=0;i<uTears;i++){vec4 at=uTear[i],more=uTearMore[i];float row=floor(uv.y/(.0263*at.w)),h=h21(vec2(row,more.x)),by=exp(-abs(uv.y-at.y)/at.w*2.28)*exp(-abs(uv.x-at.x)/at.z*.863);p.x+=more.y*by*step(.72,h)*(h21(vec2(row,more.x+5.))-.5)*.118*at.z;s+=more.y*by*.0138*at.z;}
  vec4 was=texture(diffuseRect,uv),l=ring(p);
  if(p==uv&&s==0.&&max(l.a,max(l.r,max(l.g,l.b)))<.00004){frag_color=was;return;}
  vec3 c=texture(diffuseRect,p).rgb;
  if(s>0.){c=vec3(texture(diffuseRect,p+vec2(s,0)).r,c.g,texture(diffuseRect,p-vec2(s,0)).b);vec4 r=ring(p+vec2(s,0)),b=ring(p-vec2(s,0));l=vec4(r.r,l.g,b.b,(r.a+l.a+b.a)/3.);}
  // Only what the ring changes is added, so the picture is untouched to the last digit wherever the ring is not.
  vec3 x=unfilm(pow(c,vec3(2.2))),before=pow(film(x),vec3(1./2.2));
  // Glass and ring were made for a ground no brighter than a dull day's. Against a white wall or sky they keep that look.
  float most=max(x.r,max(x.g,x.b));x*=mix(1.,min(1.,.85/max(most,1e-4)),smoothstep(0.,.6,l.a));
  c+=pow(film(x*(1.-l.a)+l.rgb),vec3(1./2.2))-before;c+=(h21(gl_FragCoord.xy+fract(uT)*91.)-.5)*.004;
  frag_color=vec4(c,was.a);}
#endif
