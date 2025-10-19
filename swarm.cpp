#include <SFML/Graphics.hpp>
#include <SFML/Network.hpp>
#include <vector>
#include <cmath>
#include <iostream>
#include <deque>
#include <sstream>
#include <ctime>

// --- Estrutura auxiliar para vetores 2D ---
struct Vec {
    float x=0, y=0;
    Vec() {}
    Vec(float _x, float _y): x(_x), y(_y) {}
    Vec operator+(const Vec& o) const { return Vec(x+o.x, y+o.y); }
    Vec operator-(const Vec& o) const { return Vec(x-o.x, y-o.y); }
    Vec operator*(float s) const { return Vec(x*s, y*s); }
    Vec operator/(float s) const { return Vec(x/s, y/s); }
    Vec& operator+=(const Vec& o){ x+=o.x; y+=o.y; return *this; }
    Vec& operator-=(const Vec& o){ x-=o.x; y-=o.y; return *this; }
    float len() const { return std::sqrt(x*x + y*y); }
    Vec normalized() const { float l = len(); return (l>1e-6f) ? Vec(x/l,y/l) : Vec(0,0); }
};
Vec clampVec(const Vec& v, float maxlen){
    float l = v.len();
    return (l <= maxlen) ? v : v * (maxlen / l);
}

// --- Estrutura do Boid ---
struct Boid {
    Vec pos, vel, acc;
    float radius;
    sf::Color color;
    std::deque<Vec> trail;
    size_t trailLen = 15;

    Boid(float x, float y, float r = 6.0f)
        : pos(x,y), vel(0,0), acc(0,0), radius(r) {
        color = sf::Color(200, 180, 255);
    }

    void applyForce(const Vec& f){ acc += f; }

    void update(float dt, float maxSpeed){
        vel += acc * dt;
        vel = clampVec(vel, maxSpeed);
        pos += vel * dt;
        acc = Vec(0,0);

        trail.push_front(pos);
        if(trail.size() > trailLen) trail.pop_back();
    }
};

int main(){
    const unsigned W = 1200, H = 800;
    sf::RenderWindow window(sf::VideoMode(W,H), "Enxame de Bolinhas - Rastro Meteoro");
    window.setFramerateLimit(120);

    // Fonte e FPS
    sf::Font font;
    if (!font.loadFromFile("arial.ttf") &&
        !font.loadFromFile("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
        std::cerr << "⚠️  Fonte não encontrada! Coloque 'arial.ttf' na pasta.\n";
    }
    sf::Text fpsText;
    fpsText.setFont(font);
    fpsText.setCharacterSize(18);
    fpsText.setFillColor(sf::Color::White);
    fpsText.setOutlineColor(sf::Color(0,0,0,150));
    fpsText.setOutlineThickness(2.f);
    fpsText.setPosition(10.f, 10.f);

    // Parâmetros do enxame
    const int   N = 200;
    const float R = 3.5f;
    const float MAX_SPEED = 500.0f;
    const float MAX_FORCE = 850.0f;
    const float SEEK_WEIGHT = 3.0f;             
    const float SEPARATION_DIST = 10.0f * R;
    const float SEPARATION_WEIGHT = 5.5f;
    const float PUSH_APART_FACTOR = 0.1f;
    const float MOUSE_REPULSION_RADIUS = 40.0f;
    const float MOUSE_REPULSION_FORCE  = 2000.0f;
    const float trailThickness = 3.0f;
    const size_t trailLength = 25;

    // Criação dos boids
    std::vector<Boid> boids; boids.reserve(N);
    std::srand((unsigned)time(nullptr));
    for(int i=0;i<N;i++){
        float x = 100 + std::rand() % (W-200);
        float y = 100 + std::rand() % (H-200);
        Boid b(x,y,R);
        b.color = sf::Color(150 + (std::rand()%100), 150 + (std::rand()%100), 255);
        b.trailLen = trailLength;
        boids.push_back(b);
    }

    // Inicializa UDP
    sf::UdpSocket udpSocket;
    if(udpSocket.bind(5005) != sf::Socket::Done){
        std::cerr << "Erro ao bindar UDP na porta 5005\n";
        return -1;
    }
    udpSocket.setBlocking(false);

    Vec mouse(W/2.0f, H/2.0f);     // posição inicial
    Vec lastMouse = mouse;           // última posição válida
    float smoothing = 0.25f;         // suavização do movimento

    sf::Clock clock;
    float fpsSmooth = 0.f;

    while(window.isOpen()){
        sf::Event ev;
        while(window.pollEvent(ev)){
            if(ev.type == sf::Event::Closed) window.close();
            if(ev.type == sf::Event::KeyPressed && ev.key.code == sf::Keyboard::Escape) window.close();
        }

        // Recebe coordenadas do Python
        char buffer[128];
        std::size_t received = 0;
        sf::IpAddress sender;
        unsigned short port;
        if(udpSocket.receive(buffer, sizeof(buffer), received, sender, port) == sf::Socket::Done){
            std::string msg(buffer, received);
            std::stringstream ss(msg);
            float x_norm, y_norm;
            if(ss >> x_norm >> y_norm){
                // Normaliza
                x_norm = std::clamp(x_norm, 0.f, 1.f);
                y_norm = std::clamp(y_norm, 0.f, 1.f);

                Vec newMouse(x_norm * W, y_norm * H);

                // Suaviza movimento
                mouse.x = lastMouse.x * (1.0f - smoothing) + newMouse.x * smoothing;
                mouse.y = lastMouse.y * (1.0f - smoothing) + newMouse.y * smoothing;

                lastMouse = mouse; // atualiza última posição válida
            }
        } else {
            // Não recebeu nada: mantém mouse na última posição
            mouse = lastMouse;
        }

        // deltaTime e FPS
        float dt = clock.restart().asSeconds();
        if(dt > 0.05f) dt = 0.05f;
        float fps = 1.f / dt;
        fpsSmooth = 0.9f * fpsSmooth + 0.1f * fps;
        fpsText.setString("FPS: " + std::to_string((int)fpsSmooth));

        // --- Física do enxame ---
        for(size_t i=0;i<boids.size();++i){
            Boid &b = boids[i];

            // Atração ao dedo/punho
            Vec desired = mouse - b.pos;
            float d = desired.len();
            if(d > 0.001f){
                desired = desired.normalized() * MAX_SPEED;
                Vec steer = clampVec(desired - b.vel, MAX_FORCE) * SEEK_WEIGHT;
                b.applyForce(steer);
            }

            // Repulsão do dedo/punho
            if(d < MOUSE_REPULSION_RADIUS && d > 0.001f){
                Vec repel = (b.pos - mouse).normalized();
                float strength = (1.0f - d / MOUSE_REPULSION_RADIUS) * MOUSE_REPULSION_FORCE;
                b.applyForce(repel * strength);
            }

            // Separação
            Vec sep(0,0); int count=0;
            for(size_t j=0;j<boids.size();++j){
                if(j==i) continue;
                Vec diff = b.pos - boids[j].pos;
                float dist = diff.len();
                if(dist>0 && dist<SEPARATION_DIST){ sep += diff.normalized()*(SEPARATION_DIST-dist)/SEPARATION_DIST; count++; }
            }
            if(count>0){ sep = clampVec(sep/(float)count*MAX_FORCE, MAX_FORCE)*SEPARATION_WEIGHT; b.applyForce(sep); }
        }

        // Atualização e correções
        for(auto &b : boids){ 
            b.update(dt, MAX_SPEED);
            if(b.pos.x<b.radius){ b.pos.x=b.radius; b.vel.x*=-0.5f; }
            if(b.pos.x>W-b.radius){ b.pos.x=W-b.radius; b.vel.x*=-0.5f; }
            if(b.pos.y<b.radius){ b.pos.y=b.radius; b.vel.y*=-0.5f; }
            if(b.pos.y>H-b.radius){ b.pos.y=H-b.radius; b.vel.y*=-0.5f; }
        }

        for(int it=0; it<2; ++it){
            for(size_t i=0;i<boids.size();++i){
                for(size_t j=i+1;j<boids.size();++j){
                    Boid &a=boids[i], &b=boids[j];
                    Vec diff = b.pos - a.pos;
                    float dist=diff.len(), minDist=a.radius+b.radius;
                    if(dist>0 && dist<minDist){ Vec push=diff.normalized()*((minDist-dist)*0.5f*PUSH_APART_FACTOR); b.pos+=push; a.pos-=push; }
                }
            }
        }

        // --- Renderização ---
        window.clear(sf::Color(25,25,30));

        // Círculo do punho/mão
        sf::CircleShape target(8); 
        target.setOrigin(8,8); 
        target.setPosition(mouse.x, mouse.y); 
        target.setFillColor(sf::Color(255,0,0,180)); 
        window.draw(target);

        // Rastro e bolinhas
        for(const auto &b : boids){
            if(b.trail.size()<2) 
                continue;

            for(size_t i=1;i<b.trail.size();++i){
                Vec p1=b.trail[i-1], p2=b.trail[i]; Vec dir=p2-p1;
                if(dir.len()<0.5f) 
                    continue; 
                
                dir = dir.normalized();
                Vec perp(-dir.y,dir.x);
                float t=(float)i/b.trail.size(); float width=trailThickness*(1.0f-t); sf::Color c=b.color; c.a=(sf::Uint8)(255*(1.0f-t*t));
                sf::VertexArray quad(sf::TriangleStrip,4);
                quad[0].position=sf::Vector2f(p1.x+perp.x*width,p1.y+perp.y*width);
                quad[1].position=sf::Vector2f(p1.x-perp.x*width,p1.y-perp.y*width);
                quad[2].position=sf::Vector2f(p2.x+perp.x*width,p2.y+perp.y*width);
                quad[3].position=sf::Vector2f(p2.x-perp.x*width,p2.y-perp.y*width);
                for(int k=0;k<4;k++) quad[k].color=c;
                window.draw(quad);
            }
        }

        for(const auto &b: boids){ 
            sf::CircleShape c(b.radius); 
            c.setOrigin(b.radius,b.radius); 
            c.setPosition(b.pos.x,b.pos.y); 
            c.setFillColor(b.color); 
            window.draw(c); 
        }

        window.draw(fpsText);
        window.display();
    }

    return 0;
}
