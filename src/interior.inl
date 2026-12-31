// The studio and reading room are built to scale. All surfaces, including
// the far side of the island, are visible to reflection and shadow rays.
void bevel(V p,V r,V tint,Material mat,float radius=.006f){
    rigid::Sculpt shape;
    shape.block(p,r,std::min(radius,std::min({r.x,r.y,r.z})*.9f),tint,mat);
    auto first=count();
    m.vertices.insert(m.vertices.end(),shape.mesh.vertices.begin(),shape.mesh.vertices.end());
    for(auto i:shape.mesh.indices)m.indices.push_back(first+i);
}
void housePlant(V root,float height,int leaves){
    V pot{.39f,.313f,.248f};
    cylinder(root,root+Y*height*.42f,height*.159f,height*.228f,pot,Linen,26,true);
    cylinder(root+Y*height*.414f,root+Y*height*.456f,height*.245f,height*.245f,pot,Linen,26,true);
    cylinder(root+Y*height*.456f,root+Y*height*.463f,height*.21f,height*.21f,{.127f,.083f,.057f},Stone,26,true);
    for(int n=0;n<leaves;n++){
        V D=dir(n*2.39996f),side=cross(D,Y);
        float u=sqrtf(float(n)/leaves);
        V start=root+Y*.451f*height+D*(.18f*u*height);
        V ext=(Y*(.69f-.637f*u)+D*(u*.422f))*height*randf(.67f,1.26f);
        V tint=mix({.046f,.137f,.042f},{.34f,.526f,.106f},randf());
        blade(start,ext,Y,side,.154f*height,.049f*height,-.193f,tint,10);
    }
}
#include "kitchen.inl"
// Quilted upholstery. The seams and button depressions are geometric so
// the moving strip of sunshine also changes the texture's small shadows.
void cushion(V p,V U,V W,V N,float width,float depth,float thick,V color,bool tuft){
    uint32_t first=count();
    constexpr int n=78,h=57;
    auto sample=[&](float a,float b){
        float x=a*width,y=b*depth;
        float sag=fabsf(a*a*a*a*a*a)+fabsf(b*b*b*b*b*b);
        float shift=.026f*(1.f-sag)-.018f*powf(std::max(.0f,sag-.64f),1.31f);
        if(tuft){
            float d=fminf(.50f,5.f*hypotf(std::remainder(x,.183f),std::remainder(y,.164f)));
            shift-=.046f*expf(-d*d*18.6f)+.018f*expf(-d*d*5.15f);
            shift+=.0081f*fabsf(sinf(17.167f*x)*sinf(19.15f*y));
        }
        shift+=.00168f*sinf(31.f*a+5.f*sinf(14.f*b))*(.4f+sag);
        return p+U*(x*(1-.055f*b*b*b*b))+W*(y*(1-.062f*a*a*a*a))+N*(thick+shift-.011f*sag);
    };
    for(int j=0;j<=h;j++)for(int i=0;i<=n;i++){
        float a=float(i)*2/n-1,b=float(j)*2/h-1;
        V pos=sample(a,b);
        V normal=norm(cross(sample(a,b+.003f)-sample(a,b-.003f),sample(a+.003f,b)-sample(a-.003f,b)));
        if(dot(normal,N)<0)normal=-normal;
        m.vertices.push_back({pos,normal,{a,b},color,Linen});
        uint32_t k=first+j*(n+1)+i;
        if(i*j)span(k-n-2,k-1,k,k-n-1);
    }
    for(int j=0;j<=h;j++)for(int i=0;i<=n;i++){
        uint32_t k=first+j*(n+1)+i;
        V pos=m.vertices[k].pos;
        auto edge=[&](uint32_t prev){
            V t=m.vertices[prev].pos;
            cylinder(t,pos,.0042f,.0042f,color*.787f,Linen,7);
            V q=norm(cross(N,t-pos));
            quad(pos,t,t-N*(1.9f*thick),pos-N*(1.9f*thick),q,color*.848f,Linen);
        };
        if(i&&(j==0||j==h))edge(k-1);
        if(j&&(i==0||i==n))edge(k-n-1);
    }
    V base=p-N*(.83f*thick);
    quad(base-U*width-W*depth,base-U*width+W*depth,base+U*width+W*depth,base+U*width-W*depth,-N,color*.8f,Linen);
    if(tuft)for(int a=-2;a<=2;a++)for(int b=-1;b<=1;b++){
        float u=a*.183f/width,v=b*.164f/depth;
        if(fabsf(u)<.975f&&fabsf(v)<.975f)cobble(sample(u,v)+N*.002f,{.0092f,.0095f,.0092f},color*.61f,Linen,10);
    }
}
#include "reading.inl"
