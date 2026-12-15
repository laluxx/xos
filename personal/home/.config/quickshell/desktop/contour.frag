// Analytic, radial rounded-perimeter renderer. Qt ShaderEffect ABI.
// Source is compiled locally with the installed Qt shader baker. No textures,
// no per-frame mesh upload; each tile evaluates global screen coordinates.
#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 screenSize;
    vec2 tileOrigin;
    vec2 tileSize;
    float margin;
    float radius;
    float depth;
    float lineWidth;
    float exponent;
    float phase;
    float cycles;
    float floorLevel;
    float innerReach;
    float innerWeight;
    float fillWeight;
    float haloWeight;
    float haloWidth;
    vec4 ink;
    vec4 accent;
    vec4 edgeWeights;
    vec4 b0; vec4 b1; vec4 b2; vec4 b3;
    vec4 b4; vec4 b5; vec4 b6; vec4 b7;
    vec4 b8; vec4 b9; vec4 b10; vec4 b11;
    vec4 b12; vec4 b13; vec4 b14; vec4 b15;
};
const float HALF_PI = 1.5707963267948966;

float band(int index) {
    vec4 g;
    int slot = index / 4;
    if (slot == 0) g=b0; else if (slot == 1) g=b1;
    else if (slot == 2) g=b2; else if (slot == 3) g=b3;
    else if (slot == 4) g=b4; else if (slot == 5) g=b5;
    else if (slot == 6) g=b6; else if (slot == 7) g=b7;
    else if (slot == 8) g=b8; else if (slot == 9) g=b9;
    else if (slot == 10) g=b10; else if (slot == 11) g=b11;
    else if (slot == 12) g=b12; else if (slot == 13) g=b13;
    else if (slot == 14) g=b14; else g=b15;
    return g[index % 4];
}

// Ray from the display center intersects the rounded rectangle. A straight
// side uses the rectangle hit; a corner solves the circle quadratic.
float boundaryDistance(vec2 dir, vec2 halfExtent, vec2 core, float r) {
    vec2 v = abs(dir);
    float t = min(halfExtent.x/max(v.x,0.000001),halfExtent.y/max(v.y,0.000001));
    vec2 hit = t*v;
    if (hit.x > core.x && hit.y > core.y) {
        float d = dot(v,core);
        t = d+sqrt(max(0.0,d*d-dot(core,core)+r*r));
    }
    return t;
}

// Clockwise arc-length coordinate, starting on the top at its left tangent.
// The adjacent edge weights interpolate at corner midpoints, not at tile seams.
vec2 perimeter(vec2 p, vec2 c, float r) {
    float h=2.0*c.x, v=2.0*c.y, a=HALF_PI*r;
    float s, weight;
    vec2 q=abs(p)-c;
    if (q.x>0.0001 && q.y>0.0001) {
        float f;
        int first, second;
        if (p.x>=0.0 && p.y<0.0) { f=atan(q.x,q.y)/HALF_PI; s=h+a*f; first=0;second=1; }
        else if (p.x>=0.0) { f=atan(q.y,q.x)/HALF_PI; s=h+a+v+a*f;first=1;second=2; }
        else if (p.y>=0.0) { f=atan(q.x,q.y)/HALF_PI; s=2.0*h+v+2.0*a+a*f;first=2;second=3; }
        else { f=atan(q.y,q.x)/HALF_PI; s=2.0*h+2.0*v+3.0*a+a*f;first=3;second=0; }
        weight=mix(edgeWeights[first],edgeWeights[second],smoothstep(0.45,0.55,f));
    } else if (q.y>=q.x && p.y<0.0) { s=p.x+c.x;weight=edgeWeights.x; }
    else if (q.x>q.y && p.x>=0.0) { s=h+a+p.y+c.y;weight=edgeWeights.y; }
    else if (q.y>=q.x) { s=h+v+2.0*a+c.x-p.x;weight=edgeWeights.z; }
    else { s=2.0*h+v+3.0*a+c.y-p.y;weight=edgeWeights.w; }
    return vec2(s/max(1.0,2.0*h+2.0*v+4.0*a),weight);
}

float stroke(float distanceToLine, float width, float aa) {
    return 1.0-smoothstep(max(0.0,width*0.5-aa),width*0.5+aa,abs(distanceToLine));
}
vec4 over(vec4 below,vec4 above) { return above+below*(1.0-above.a); }

void main() {
    vec2 p=tileOrigin+qt_TexCoord0*tileSize-screenSize*0.5;
    vec2 h=max(vec2(1.0),screenSize*0.5-margin);
    float r=min(radius,min(h.x,h.y));
    vec2 c=h-r;
    float actual=length(p);
    vec2 dir=actual>0.00001?p/actual:vec2(1.0,0.0);
    float boundary=boundaryDistance(dir,h,c,r);
    vec2 field=perimeter(dir*boundary,c,r);
    float frequency=1.0-abs(2.0*fract((field.x+phase)*cycles)-1.0);
    float i=clamp(frequency*63.0,0.0,63.0);
    float level=mix(band(int(floor(i))),band(min(63,int(floor(i))+1)),fract(i));
    float amplitude=depth*max(floorLevel,pow(clamp(level,0.0,1.0),exponent));
    float outer=boundary-max(0.0,min(amplitude,boundary*0.8));
    float inner=boundary-max(0.0,min(amplitude*innerReach,boundary*0.8));
    float d=actual-outer, e=actual-inner;
    float aa=max(0.5,0.5*fwidth(d));
    float ai=max(0.5,0.5*fwidth(e));
    float fill=(smoothstep(-aa,aa,d)*(1.0-smoothstep(-ai,ai,e)))*fillWeight;
    float halo=(1.0-smoothstep(lineWidth*0.5,lineWidth*0.5+max(0.5,haloWidth*0.5),abs(d)))*haloWeight*0.4;
    vec4 result=ink*halo;
    result=over(result,accent*fill);
    result=over(result,accent*(stroke(e,lineWidth*0.55,ai)*innerWeight*0.6));
    result=over(result,ink*stroke(d,lineWidth,aa));
    fragColor=result*(field.y*qt_Opacity);
}
