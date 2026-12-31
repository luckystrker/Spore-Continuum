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
}
