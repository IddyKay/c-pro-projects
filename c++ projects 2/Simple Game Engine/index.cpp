// ============================================================================
// PROJECT 1: 2D GAME ENGINE WITH OpenGL
// Features: Entity-Component-System, Physics, Sprite Batching, Scene Management
// ============================================================================

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>
#include <memory>
#include <unordered_map>
#include <typeindex>
#include <algorithm>
#include <fstream>
#include <sstream>

// Shader sources
const char* vertexShaderSource = R"(
    #version 330 core
    layout (location = 0) in vec2 aPos;
    layout (location = 1) in vec2 aTexCoord;
    layout (location = 2) in vec4 aColor;
    
    out vec2 TexCoord;
    out vec4 VertexColor;
    
    uniform mat4 projection;
    uniform mat4 model;
    
    void main() {
        gl_Position = projection * model * vec4(aPos, 0.0, 1.0);
        TexCoord = aTexCoord;
        VertexColor = aColor;
    }
)";

const char* fragmentShaderSource = R"(
    #version 330 core
    in vec2 TexCoord;
    in vec4 VertexColor;
    
    out vec4 FragColor;
    
    uniform sampler2D texture1;
    uniform bool useTexture;
    
    void main() {
        if (useTexture) {
            FragColor = texture(texture1, TexCoord) * VertexColor;
        } else {
            FragColor = VertexColor;
        }
    }
)";

// Forward declarations
class Entity;
class Component;
class System;
class Scene;

// Type aliases
using EntityID = uint32_t;
using ComponentID = uint32_t;

// Component base class
class Component {
public:
    Entity* owner = nullptr;
    virtual ~Component() = default;
    virtual void update(float dt) {}
    virtual void render() {}
};

// Transform Component
struct Transform : public Component {
    glm::vec2 position{0.0f, 0.0f};
    glm::vec2 scale{1.0f, 1.0f};
    float rotation = 0.0f;
    
    glm::mat4 getMatrix() const {
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(position, 0.0f));
        model = glm::rotate(model, rotation, glm::vec3(0.0f, 0.0f, 1.0f));
        model = glm::scale(model, glm::vec3(scale, 1.0f));
        return model;
    }
};

// Sprite Component
struct Sprite : public Component {
    glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};
    glm::vec2 size{32.0f, 32.0f};
    GLuint textureID = 0;
    bool useTexture = false;
};

// RigidBody Component for Physics
struct RigidBody : public Component {
    glm::vec2 velocity{0.0f, 0.0f};
    glm::vec2 acceleration{0.0f, 0.0f};
    float mass = 1.0f;
    float drag = 0.98f;
    bool useGravity = true;
    bool isKinematic = false;
    
    void update(float dt) override {
        if (isKinematic) return;
        
        if (useGravity) {
            acceleration.y += 500.0f; // Gravity
        }
        
        velocity += acceleration * dt;
        velocity *= drag;
        
        if (owner) {
            auto* transform = owner->getComponent<Transform>();
            if (transform) {
                transform->position += velocity * dt;
            }
        }
        
        acceleration = glm::vec2(0.0f);
    }
    
    void addForce(const glm::vec2& force) {
        acceleration += force / mass;
    }
};

// Collider Component
struct Collider : public Component {
    glm::vec2 offset{0.0f, 0.0f};
    glm::vec2 size{32.0f, 32.0f};
    bool isTrigger = false;
    
    struct AABB {
        glm::vec2 min;
        glm::vec2 max;
    };
    
    AABB getBounds() const {
        auto* transform = owner->getComponent<Transform>();
        glm::vec2 pos = transform ? transform->position : glm::vec2(0.0f);
        pos += offset;
        
        return {
            pos - size * 0.5f,
            pos + size * 0.5f
        };
    }
    
    static bool checkCollision(const AABB& a, const AABB& b) {
        return (a.min.x <= b.max.x && a.max.x >= b.min.x) &&
               (a.min.y <= b.max.y && a.max.y >= b.min.y);
    }
};

// Entity class
class Entity {
public:
    EntityID id;
    std::string name;
    bool active = true;
    Scene* scene = nullptr;
    
    Entity(EntityID id, const std::string& name) : id(id), name(name) {}
    
    template<typename T, typename... Args>
    T* addComponent(Args&&... args) {
        auto comp = std::make_unique<T>(std::forward<Args>(args)...);
        T* ptr = comp.get();
        ptr->owner = this;
        components[typeid(T)] = std::move(comp);
        return ptr;
    }
    
    template<typename T>
    T* getComponent() {
        auto it = components.find(typeid(T));
        if (it != components.end()) {
            return static_cast<T*>(it->second.get());
        }
        return nullptr;
    }
    
    template<typename T>
    bool hasComponent() {
        return components.find(typeid(T)) != components.end();
    }
    
    void update(float dt) {
        if (!active) return;
        for (auto& [type, comp] : components) {
            comp->update(dt);
        }
    }
    
    void render() {
        if (!active) return;
        for (auto& [type, comp] : components) {
            comp->render();
        }
    }
    
private:
    std::unordered_map<std::type_index, std::unique_ptr<Component>> components;
};

// Shader class
class Shader {
public:
    GLuint ID;
    
    Shader(const char* vertexSource, const char* fragmentSource) {
        GLuint vertex = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vertex, 1, &vertexSource, NULL);
        glCompileShader(vertex);
        checkCompileErrors(vertex, "VERTEX");
        
        GLuint fragment = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fragment, 1, &fragmentSource, NULL);
        glCompileShader(fragment);
        checkCompileErrors(fragment, "FRAGMENT");
        
        ID = glCreateProgram();
        glAttachShader(ID, vertex);
        glAttachShader(ID, fragment);
        glLinkProgram(ID);
        checkCompileErrors(ID, "PROGRAM");
        
        glDeleteShader(vertex);
        glDeleteShader(fragment);
    }
    
    void use() { glUseProgram(ID); }
    
    void setMat4(const std::string& name, const glm::mat4& mat) {
        glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, glm::value_ptr(mat));
    }
    
    void setBool(const std::string& name, bool value) {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), (int)value);
    }
    
private:
    void checkCompileErrors(GLuint shader, std::string type) {
        GLint success;
        GLchar infoLog[1024];
        if (type != "PROGRAM") {
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (!success) {
                glGetShaderInfoLog(shader, 1024, NULL, infoLog);
                std::cout << "Shader Compilation Error: " << type << "\n" << infoLog << "\n";
            }
        } else {
            glGetProgramiv(shader, GL_LINK_STATUS, &success);
            if (!success) {
                glGetProgramInfoLog(shader, 1024, NULL, infoLog);
                std::cout << "Program Linking Error:\n" << infoLog << "\n";
            }
        }
    }
};

// Renderer with batching
class Renderer {
public:
    struct Vertex {
        glm::vec2 position;
        glm::vec2 texCoord;
        glm::vec4 color;
    };
    
    static const size_t MAX_BATCH_SIZE = 1000;
    
    Renderer(Shader* shader) : shader(shader) {
        init();
    }
    
    void init() {
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);
        
        glBindVertexArray(VAO);
        
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, MAX_BATCH_SIZE * 4 * sizeof(Vertex), nullptr, GL_DYNAMIC_DRAW);
        
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        std::vector<GLuint> indices;
        for (size_t i = 0; i < MAX_BATCH_SIZE; ++i) {
            GLuint offset = i * 4;
            indices.push_back(offset + 0);
            indices.push_back(offset + 1);
            indices.push_back(offset + 2);
            indices.push_back(offset + 2);
            indices.push_back(offset + 3);
            indices.push_back(offset + 0);
        }
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);
        
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoord));
        
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));
        
        glBindVertexArray(0);
    }
    
    void beginBatch() {
        vertices.clear();
    }
    
    void drawQuad(const glm::vec2& position, const glm::vec2& size, 
                  const glm::vec4& color, float rotation = 0.0f) {
        if (vertices.size() >= MAX_BATCH_SIZE * 4) {
            endBatch();
            beginBatch();
        }
        
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(position, 0.0f));
        model = glm::rotate(model, rotation, glm::vec3(0.0f, 0.0f, 1.0f));
        model = glm::scale(model, glm::vec3(size, 1.0f));
        
        glm::vec4 pos[4] = {
            model * glm::vec4(-0.5f, -0.5f, 0.0f, 1.0f),
            model * glm::vec4( 0.5f, -0.5f, 0.0f, 1.0f),
            model * glm::vec4( 0.5f,  0.5f, 0.0f, 1.0f),
            model * glm::vec4(-0.5f,  0.5f, 0.0f, 1.0f)
        };
        
        Vertex v0{glm::vec2(pos[0]), glm::vec2(0.0f, 0.0f), color};
        Vertex v1{glm::vec2(pos[1]), glm::vec2(1.0f, 0.0f), color};
        Vertex v2{glm::vec2(pos[2]), glm::vec2(1.0f, 1.0f), color};
        Vertex v3{glm::vec2(pos[3]), glm::vec2(0.0f, 1.0f), color};
        
        vertices.push_back(v0);
        vertices.push_back(v1);
        vertices.push_back(v2);
        vertices.push_back(v3);
    }
    
    void endBatch() {
        if (vertices.empty()) return;
        
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(Vertex), vertices.data());
        
        shader->use();
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, (vertices.size() / 4) * 6, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }
    
private:
    Shader* shader;
    GLuint VAO, VBO, EBO;
    std::vector<Vertex> vertices;
};

// Scene management
class Scene {
public:
    std::vector<std::unique_ptr<Entity>> entities;
    Renderer* renderer;
    glm::mat4 projection;
    
    Scene(Renderer* renderer, float width, float height) 
        : renderer(renderer), nextEntityID(1) {
        projection = glm::ortho(0.0f, width, height, 0.0f, -1.0f, 1.0f);
    }
    
    Entity* createEntity(const std::string& name) {
        auto entity = std::make_unique<Entity>(nextEntityID++, name);
        entity->scene = this;
        Entity* ptr = entity.get();
        entities.push_back(std::move(entity));
        return ptr;
    }
    
    void update(float dt) {
        // Physics update
        for (auto& entity : entities) {
            entity->update(dt);
        }
        
        // Collision detection
        std::vector<Collider*> colliders;
        for (auto& entity : entities) {
            if (auto* col = entity->getComponent<Collider>()) {
                colliders.push_back(col);
            }
        }
        
        for (size_t i = 0; i < colliders.size(); ++i) {
            for (size_t j = i + 1; j < colliders.size(); ++j) {
                auto a = colliders[i]->getBounds();
                auto b = colliders[j]->getBounds();
                
                if (Collider::checkCollision(a, b)) {
                    resolveCollision(colliders[i], colliders[j]);
                }
            }
        }
    }
    
    void resolveCollision(Collider* a, Collider* b) {
        auto* rbA = a->owner->getComponent<RigidBody>();
        auto* rbB = b->owner->getComponent<RigidBody>();
        
        if (!rbA || !rbB) return;
        
        // Simple elastic collision response
        glm::vec2 temp = rbA->velocity;
        rbA->velocity = rbB->velocity * 0.8f;
        rbB->velocity = temp * 0.8f;
        
        // Separate entities
        auto* transA = a->owner->getComponent<Transform>();
        auto* transB = b->owner->getComponent<Transform>();
        
        glm::vec2 dir = transB->position - transA->position;
        float len = glm::length(dir);
        if (len > 0) {
            dir /= len;
            transA->position -= dir * 2.0f;
            transB->position += dir * 2.0f;
        }
    }
    
    void render() {
        renderer->beginBatch();
        
        for (auto& entity : entities) {
            if (!entity->active) continue;
            
            auto* transform = entity->getComponent<Transform>();
            auto* sprite = entity->getComponent<Sprite>();
            
            if (transform && sprite) {
                renderer->drawQuad(
                    transform->position,
                    sprite->size * transform->scale,
                    sprite->color,
                    transform->rotation
                );
            }
        }
        
        renderer->endBatch();
    }
    
    Entity* findEntity(const std::string& name) {
        for (auto& entity : entities) {
            if (entity->name == name) return entity.get();
        }
        return nullptr;
    }
    
private:
    EntityID nextEntityID;
};

// Game Engine class
class GameEngine {
public:
    GLFWwindow* window;
    std::unique_ptr<Shader> shader;
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<Scene> scene;
    
    float deltaTime = 0.0f;
    float lastFrame = 0.0f;
    
    bool init(int width, int height, const char* title) {
        if (!glfwInit()) {
            std::cout << "Failed to initialize GLFW\n";
            return false;
        }
        
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        
        window = glfwCreateWindow(width, height, title, NULL, NULL);
        if (!window) {
            std::cout << "Failed to create window\n";
            glfwTerminate();
            return false;
        }
        
        glfwMakeContextCurrent(window);
        
        if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
            std::cout << "Failed to initialize GLAD\n";
            return false;
        }
        
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        
        shader = std::make_unique<Shader>(vertexShaderSource, fragmentShaderSource);
        renderer = std::make_unique<Renderer>(shader.get());
        scene = std::make_unique<Scene>(renderer.get(), width, height);
        
        shader->use();
        shader->setMat4("projection", scene->projection);
        
        return true;
    }
    
    void run() {
        createDemoScene();
        
        while (!glfwWindowShouldClose(window)) {
            float currentFrame = glfwGetTime();
            deltaTime = currentFrame - lastFrame;
            lastFrame = currentFrame;
            
            processInput();
            
            glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            
            scene->update(deltaTime);
            
            shader->use();
            shader->setMat4("projection", scene->projection);
            shader->setBool("useTexture", false);
            
            scene->render();
            
            glfwSwapBuffers(window);
            glfwPollEvents();
        }
    }
    
    void processInput() {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);
        
        // Player movement
        static Entity* player = scene->findEntity("Player");
        if (player) {
            auto* rb = player->getComponent<RigidBody>();
            if (rb) {
                if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
                    rb->addForce(glm::vec2(0.0f, -1000.0f));
                if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
                    rb->addForce(glm::vec2(0.0f, 1000.0f));
                if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
                    rb->addForce(glm::vec2(-1000.0f, 0.0f));
                if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
                    rb->addForce(glm::vec2(1000.0f, 0.0f));
                if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
                    rb->addForce(glm::vec2(0.0f, -2000.0f)); // Jump
            }
        }
    }
    
    void createDemoScene() {
        // Create player
        auto* player = scene->createEntity("Player");
        player->addComponent<Transform>()->position = glm::vec2(400.0f, 300.0f);
        player->addComponent<Sprite>()->color = glm::vec4(0.2f, 0.6f, 1.0f, 1.0f);
        auto* rb = player->addComponent<RigidBody>();
        rb->useGravity = true;
        auto* col = player->addComponent<Collider>();
        col->size = glm::vec2(32.0f, 32.0f);
        
        // Create ground
        for (int i = 0; i < 20; ++i) {
            auto* ground = scene->createEntity("Ground" + std::to_string(i));
            ground->addComponent<Transform>()->position = glm::vec2(i * 40.0f + 20.0f, 580.0f);
            ground->addComponent<Sprite>()->color = glm::vec4(0.3f, 0.3f, 0.3f, 1.0f);
            auto* grb = ground->addComponent<RigidBody>();
            grb->isKinematic = true;
            auto* gcol = ground->addComponent<Collider>();
            gcol->size = glm::vec2(40.0f, 40.0f);
        }
        
        // Create some dynamic objects
        for (int i = 0; i < 5; ++i) {
            auto* box = scene->createEntity("Box" + std::to_string(i));
            box->addComponent<Transform>()->position = glm::vec2(200.0f + i * 60.0f, 100.0f);
            box->addComponent<Sprite>()->color = glm::vec4(0.9f, 0.4f, 0.2f, 1.0f);
            auto* brb = box->addComponent<RigidBody>();
            brb->useGravity = true;
            auto* bcol = box->addComponent<Collider>();
            bcol->size = glm::vec2(30.0f, 30.0f);
        }
    }
    
    ~GameEngine() {
        glfwTerminate();
    }
};

