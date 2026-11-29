// M7a isolated feasibility experiment; not linked into the game.
// Define SPIKE_BULLET and link Bullet 3.25 to run the alternative backend.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#ifdef SPIKE_BULLET
#include <btBulletDynamicsCommon.h>
#endif

static const int N = 5, ITERATIONS = 10;
static const float RADIUS = 0.12f, LENGTH = 0.5f;
static float dt = 1.0f / 60.0f;
static bool impact = false;
struct Vec {
    float x, y, z;
    Vec(float a=0, float b=0, float c=0) : x(a), y(b), z(c) {}
    Vec operator+(Vec b) const { return Vec(x+b.x,y+b.y,z+b.z); }
    Vec operator-(Vec b) const { return Vec(x-b.x,y-b.y,z-b.z); }
    Vec operator*(float s) const { return Vec(x*s,y*s,z*s); }
};
#ifndef SPIKE_BULLET
static float length(Vec p) { return std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z); }
#endif
static Vec initial(int group, int i) { return Vec(group * 3.0f + i * LENGTH, 0, 2.0f + (i % 2) * 0.05f); }
struct Metrics {
    float joint = 0, penetration = 0; bool finite = true;
    void point(Vec p) {
        finite = finite && std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
        penetration = std::max(penetration, RADIUS - p.z);
    }
};
#ifndef SPIKE_BULLET
struct Node { Vec p, prev; };
struct Simulation {
    std::vector<Node> nodes;
    explicit Simulation(int groups) {
        for (int g=0; g<groups; ++g) for (int i=0; i<N; ++i) {
            Vec p = initial(g,i); nodes.push_back(Node{p, p - (impact ? Vec(5,0,-12)*dt : Vec())});
        }
    }
    void step() {
        for (auto &n : nodes) {
            Vec old=n.p; n.p=n.p+(n.p-n.prev)*0.999f+Vec(0,0,-9.81f*dt*dt); n.prev=old;
        }
        for (int k=0; k<ITERATIONS; ++k) {
            for (size_t base=0; base<nodes.size(); base+=N) for (int i=0; i<N-1; ++i) {
                Node &a=nodes[base+i], &b=nodes[base+i+1]; Vec d=b.p-a.p; float l=length(d);
                if (l>1e-8f) { Vec c=d*(0.5f*(l-LENGTH)/l); a.p=a.p+c; b.p=b.p-c; }
            }
            for (auto &n : nodes) if (n.p.z<RADIUS) n.p.z=RADIUS;
        }
        for (auto &n : nodes) if (n.p.z<=RADIUS && n.prev.z>n.p.z) n.prev.z=n.p.z;
    }
    void measure(Metrics &m) const {
        for (const auto &n : nodes) m.point(n.p);
        for (size_t b=0; b<nodes.size(); b+=N) for (int i=0; i<N-1; ++i)
            m.joint=std::max(m.joint,std::fabs(length(nodes[b+i+1].p-nodes[b+i].p)-LENGTH));
    }
};
#else
struct Simulation {
    btDefaultCollisionConfiguration config;
    btCollisionDispatcher dispatcher;
    btDbvtBroadphase broadphase;
    btSequentialImpulseConstraintSolver solver;
    btDiscreteDynamicsWorld world;
    btSphereShape sphere;
    btStaticPlaneShape plane;
    std::vector<btRigidBody*> bodies;
    std::vector<btPoint2PointConstraint*> joints;
    explicit Simulation(int groups) : dispatcher(&config), world(&dispatcher,&broadphase,&solver,&config),
        sphere(RADIUS), plane(btVector3(0,0,1),0) {
        world.setGravity(btVector3(0,0,-9.81f)); world.getSolverInfo().m_numIterations=ITERATIONS;
        btRigidBody::btRigidBodyConstructionInfo ground(0,nullptr,&plane);
        btRigidBody *floor=new btRigidBody(ground); bodies.push_back(floor); world.addRigidBody(floor, 1, 2);
        btVector3 inertia; sphere.calculateLocalInertia(1,inertia);
        for (int g=0; g<groups; ++g) for (int i=0; i<N; ++i) {
            Vec p=initial(g,i); btRigidBody::btRigidBodyConstructionInfo info(1,nullptr,&sphere,inertia);
            btRigidBody *body=new btRigidBody(info); btTransform t; t.setIdentity(); t.setOrigin(btVector3(p.x,p.y,p.z));
            body->setWorldTransform(t); if (impact) body->setLinearVelocity(btVector3(5,0,-12)); body->setDamping(0.01f,0.01f); body->setActivationState(DISABLE_DEACTIVATION);
            bodies.push_back(body); world.addRigidBody(body,2,1);
            if (i>0) {
                auto *joint=new btPoint2PointConstraint(*bodies[bodies.size()-2],*body,btVector3(LENGTH/2,0,0),btVector3(-LENGTH/2,0,0));
                joints.push_back(joint); world.addConstraint(joint,true);
            }
        }
    }
    ~Simulation() {
        for (auto *j : joints) { world.removeConstraint(j); delete j; }
        for (auto *b : bodies) { world.removeRigidBody(b); delete b; }
    }
    void step() { world.stepSimulation(dt,0); }
    void measure(Metrics &m) const {
        for (size_t i=1; i<bodies.size(); ++i) { auto p=bodies[i]->getWorldTransform().getOrigin(); m.point(Vec(p.x(),p.y(),p.z())); }
        for (auto *j : joints) {
            btVector3 a=j->getRigidBodyA().getWorldTransform()*j->getPivotInA();
            btVector3 b=j->getRigidBodyB().getWorldTransform()*j->getPivotInB();
            m.joint=std::max(m.joint,static_cast<float>((a-b).length()));
        }
    }
};
#endif
int main(int argc, char **argv) {
    int groups=argc>1 ? std::atoi(argv[1]) : 1;
    if (groups<1 || groups>128) { std::fprintf(stderr,"groups must be 1..128\n"); return 2; }
    int hz=argc>2 ? std::atoi(argv[2]) : 60;
    if (hz!=30 && hz!=60 && hz!=120) { std::fprintf(stderr,"hz must be 30, 60 or 120\n"); return 2; }
    impact=argc>3 && std::atoi(argv[3])!=0;
    // Optional fixed 120 Hz accumulator, at most four steps per render frame.
    // A synthetic 250 ms stall replaces one frame; excess whole steps are dropped.
    const bool schedule=argc>4 && std::atoi(argv[4])!=0;
    const bool stall=argc>5 && std::atoi(argv[5])!=0;
    if (stall && !schedule) { std::fprintf(stderr,"stall requires scheduler\n"); return 2; }
    dt=schedule ? 1.0f/120.0f : 1.0f/hz;
    Simulation sim(groups); Metrics metrics;
    int steps=0, dropped=0, maxFrameSteps=0;
    double accumulator=0, stepSeconds=schedule ? 1.0/120.0 : 1.0/hz;
    auto start=std::chrono::steady_clock::now();
    for (int frame=0; frame<10*hz; ++frame) {
        accumulator += stall && frame==2 ? 0.25 : 1.0/hz;
        int frameSteps=0;
        int limit=schedule ? 4 : 1;
        while (accumulator+1e-12 >= stepSeconds && frameSteps<limit) {
            sim.step(); sim.measure(metrics); accumulator-=stepSeconds; ++steps; ++frameSteps;
        }
        maxFrameSteps=std::max(maxFrameSteps,frameSteps);
        if (schedule) {
            int excess=static_cast<int>((accumulator+1e-12)/stepSeconds);
            dropped+=excess; accumulator-=excess*stepSeconds;
        }
    }
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();

#ifdef SPIKE_BULLET
    const char *backend="bullet";
#else
    const char *backend="custom";
#endif
    std::printf("%s groups=%d impact=%d schedule=%d stall=%d frame_hz=%d steps=%d dropped=%d max_frame_steps=%d dt=%.6f elapsed_ms=%.3f us_per_step=%.3f max_joint_error=%.6f max_floor_penetration=%.6f finite=%d\n",backend,groups,impact,schedule,stall,hz,steps,dropped,maxFrameSteps,dt,ms,ms*1000/steps,metrics.joint,metrics.penetration,metrics.finite);
    // Sanity checks only, deliberately not gameplay acceptance thresholds.
    bool schedulerOk = steps>0 && maxFrameSteps <= (schedule ? 4 : 1);
    if (schedule && !stall) schedulerOk = schedulerOk && steps == 1200 && dropped == 0;
    if (schedule && stall) schedulerOk = schedulerOk && steps == 1200 - 120/hz + 4 && dropped == 26;
    return schedulerOk && metrics.finite && metrics.joint < 0.25f && metrics.penetration < 0.25f ? 0 : 1;
}
