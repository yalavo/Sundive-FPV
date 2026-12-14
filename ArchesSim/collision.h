#pragma once
#include "../Arches/world.h"

namespace collision {
using flight::V;
namespace detail {

// Adjacent faces in the generated surface nets and terrain strips share
// vertices. Indexing small runs keeps the BVH quick to build at launch.
constexpr unsigned run = 32 * 3;
constexpr unsigned branch = ~0u;
struct Box {
    V lo{1e30f,1e30f,1e30f}, hi{-1e30f,-1e30f,-1e30f};
    void add(V p) {
        lo = {std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi = {std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
    bool overlaps(const Box &b) const {
        return lo.x<=b.hi.x && hi.x>=b.lo.x && lo.y<=b.hi.y &&
               hi.y>=b.lo.y && lo.z<=b.hi.z && hi.z>=b.lo.z;
    }
};
struct Node {
    Box box;
    unsigned first=branch, end=0; // Child range for branches, mesh range for leaves.
};
inline std::vector<Node> nodes;
inline std::vector<V> points;
inline std::vector<unsigned> indices;

// Emit in preorder. Skipping a rejected box goes straight to the first
// node outside its subtree, so queries do not allocate or need a stack.
inline void partition(Node *begin, Node *end) {
    Node &node=nodes.emplace_back();
    if(end-begin==1) {
        node=*begin;
    } else {
        for(auto p=begin;p!=end;++p) {
            node.box.add(p->box.lo);
            node.box.add(p->box.hi);
        }
        V size=world::operator-(node.box.hi,node.box.lo);
        auto axis=size.x>size.y && size.x>size.z ? &V::x : size.y>size.z ? &V::y : &V::z;
        auto mid=begin+(end-begin)/2;
        std::nth_element(begin,mid,end,[axis](const Node &a,const Node &b) {
            return a.box.lo.*axis+a.box.hi.*axis < b.box.lo.*axis+b.box.hi.*axis;
        });
        partition(begin,mid);
        partition(mid,end);
        node.end=unsigned(nodes.size());
    }
}

template<class Test>
inline bool visit(const Box &bounds, Test test) {
    for(unsigned i=0;i<nodes.size();) {
        const Node &node=nodes[i++];
        if(!node.box.overlaps(bounds)) {
            if(node.first==branch) i=node.end;
            continue;
        }
        if(node.first==branch) continue;
        for(unsigned j=node.first;j<node.end;j+=3) {
            V a=points[indices[j]], b=points[indices[j+1]], c=points[indices[j+2]];
            Box face;
            face.add(a); face.add(b); face.add(c);
            if(face.overlaps(bounds) && test(a,b,c)) return true;
        }
    }
    return false;
}

// Compute in double precision for thin triangles, grazing motion and long
// sweeps. Inputs are still the exact single-precision vertices sent to Metal.
using D=flight::tracking::D;
inline D wide(V v) { return {v.x,v.y,v.z}; }
inline double dot(D a,D b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline D cross(D a,D b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline double unitRange(double s) { return std::clamp(s,0.,1.); }

// Closest points on the centre sweep p+s*d and a mesh edge a+t*e.
inline double edgeDistance2(D p,D d,double dd,D a,D e) {
    D w=p-a;
    double ee=dot(e,e), de=dot(d,e), dw=dot(d,w), ew=dot(e,w);
    double det=dd*ee-de*de;
    double s=det>0 ? unitRange((de*ew-dw*ee)/det) : 0.;
    double t=ee>0 ? unitRange((ew+de*s)/ee) : 0.;
    if(dd>0) s=unitRange((de*t-dw)/dd);
    D delta=w+d*s-e*t;
    return dot(delta,delta);
}

inline bool touches(D p,D d,double dd,double r2,D a,D b,D c) {
    D ab=b-a, bc=c-b, ca=a-c, n=cross(ab,c-a);
    double nn=dot(n,n);
    if(nn>0) {
        // The closest interior contact is at the plane crossing, or the
        // nearer endpoint. All remaining minima touch one of the edges.
        double start=dot(n,p-a), rate=dot(n,d);
        double t=rate!=0 ? unitRange(-start/rate) : 0;
        double gap=t==0 ? start : t==1 ? start+rate : 0;
        if(gap*gap>r2*nn) return false;
        D q=p+d*t;
        if(dot(n,cross(ab,q-a))>=0 && dot(n,cross(bc,q-b))>=0 &&
           dot(n,cross(ca,q-c))>=0) return true;
    }
    return edgeDistance2(p,d,dd,a,ab)<=r2 || edgeDistance2(p,d,dd,b,bc)<=r2 ||
           edgeDistance2(p,d,dd,c,ca)<=r2;
}
} // namespace detail

// Called after world::build(). The renderer may then free both CPU buffers.
inline void build() {
    using namespace detail;
    points.resize(world::solidN);
    for(unsigned i=0;i<world::solidN;++i) points[i]=world::vertices[i].p;
    indices.assign(world::indices.begin(),world::indices.begin()+world::solidFaces*3);
    nodes.clear();
    if(indices.empty()) return;
    std::vector<Node> leaves;
    leaves.reserve(indices.size()/run+65536);
    for(unsigned first=0;first<indices.size();) {
        Node &leaf=leaves.emplace_back();
        leaf.first=first;
        unsigned end=std::min(first+run,unsigned(indices.size()));
        // Far tiles are sorted by distance to the route. Two neighbours
        // in the index buffer can be kilometres apart. End a run if the
        // next face makes it span more than one 32 m terrain tile.
        for(;first<end;first+=3) {
            Box box=leaf.box;
            for(unsigned k=first;k<first+3;++k) box.add(points[indices[k]]);
            if(first>leaf.first && (box.hi.x-box.lo.x>32 || box.hi.z-box.lo.z>32)) break;
            leaf.box=box;
        }
        leaf.end=first;
    }
    nodes.reserve(2*leaves.size()-1); // Keeps references stable in partition().
    partition(leaves.data(),leaves.data()+leaves.size());
}

inline bool hit(V prev,V next,float radius=.20f) {
    using namespace detail;
    using world::operator+;
    using world::operator-;
    V pad{radius,radius,radius};
    Box bounds;
    bounds.add(prev); bounds.add(next);
    bounds.lo=bounds.lo-pad; bounds.hi=bounds.hi+pad;
    D p=wide(prev), d=wide(next)-p;
    double dd=dot(d,d), r2=double(radius)*radius;
    return visit(bounds,[&](V a,V b,V c) {
        return touches(p,d,dd,r2,wide(a),wide(b),wide(c));
    });
}

// Downward ray to the nearest surface below the aircraft. A bridge counts
// when flying over it, while its roof is ignored when inside the opening.
inline float heightAGL(V p) {
    using namespace detail;
    Box ray{{p.x,-1e30f,p.z},p};
    visit(ray,[&](V a,V b,V c) {
        D u=wide(b)-wide(a), v=wide(c)-wide(a), w=wide(p)-wide(a);
        double det=u.x*v.z-u.z*v.x;
        if(det==0) return false;
        double s=(w.x*v.z-w.z*v.x)/det;
        double t=(u.x*w.z-u.z*w.x)/det;
        if(s>=0 && t>=0 && s+t<=1.) {
            float y=float(a.y+s*u.y+t*v.y);
            if(y<=p.y) ray.lo.y=std::max(ray.lo.y,y);
        }
        return false;
    });
    float ground=ray.lo.y>-1e30f ? ray.lo.y : world::earth(p.x,p.z);
    return std::max(0.f,p.y-ground);
}
} // namespace collision
