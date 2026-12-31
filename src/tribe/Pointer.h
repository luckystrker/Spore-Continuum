#pragma once
#include "Village.h"

namespace village {
// Infer screen axes from the centre ray and two quarter-screen samples. This
// is independent of GA's renderer matrix storage order and camera field of view.
inline float dot(Point p,Point q){return p.x*q.x+p.y*q.y+p.z*q.z;}
inline Point sub(Point p,Point q){return {p.x-q.x,p.y-q.y,p.z-q.z};}
inline Point scaleBy(Point p,float k){return {p.x*k,p.y*k,p.z*k};}
struct Projection {
    Point origin{},forward{},east{},south{};
    float width=0,height=0;
    bool screen(Point point,float& x,float& y)const{
        auto rel=sub(point,origin);
        float d=dot(rel,forward),ex=dot(east,forward),sy=dot(south,forward);
        if(width<100 || height<100 || !(d>1.f && ex>.05f && sy>.05f))return false;
        auto a=sub(scaleBy(east,1.f/ex),forward);
        auto b=sub(scaleBy(south,1.f/sy),forward);
        auto p=sub(scaleBy(rel,1.f/d),forward);
        float aa=dot(a,a),bb=dot(b,b),ab=dot(a,b),det=aa*bb-ab*ab;
        if(!(det>.0000001f))return false;
        float px=dot(p,a),py=dot(p,b);
        x=width*(.5f+.25f*(px*bb-py*ab)/det);
        y=height*(.5f+.25f*(py*aa-px*ab)/det);
        return x>=11 && x<width-11 && y>=28 && y<height-10;
    }
};
// Resolve projected labels in screen space, reserving the active menu first.
// The calling code submits targets before scenery. Hide excess captions
// instead of piling them on top of a target or drifting far from the object.
struct Labels {
    struct Box {
        float left=0,top=0,right=0,bottom=0;
        bool hits(const Box& b)const{
            return left<b.right+3 && right+3>b.left && top<b.bottom+3 && bottom+3>b.top;
        }
    };
    float wide=0,tall=0;
    Box taken[9]{};
    int used=0;
    void reset(float width,float height,Box reserved){
        wide=width;tall=height;used=0;
        if(reserved.right>reserved.left && reserved.bottom>reserved.top)taken[used++]=reserved;
    }
    bool place(float x,float y,float width,Box& result){
        if(used>=9 || !(width>=24 && width<=wide-12 && x>=0 && x<wide && y>=0 && y<tall))return false;
        float left=x-width*.5f;
        if(left<6)left=6;
        if(left+width>wide-6)left=wide-6-width;
        for(float offset:{-30.f,-57.f,6.f,-84.f}){
            Box candidate{left,y+offset,left+width,y+offset+24};
            if(candidate.top<6 || candidate.bottom>tall-6)continue;
            bool blocked=false;
            for(int j=0;j<used;++j)if(taken[j].hits(candidate)){blocked=true;break;}
            if(blocked)continue;
            result=taken[used++]=candidate;
            return true;
        }
        return false;
    }
};
}
