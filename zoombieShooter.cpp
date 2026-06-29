#define GL_SILENCE_DEPRECATION
#include <GLUT/glut.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <math.h>
#include <vector>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#elif defined(__APPLE__)
#include <signal.h>
#include <sys/types.h>
#endif

int width = 1000, height = 700;

float wallLeft = -10;
float wallRight = 10;
float wallBottom =-2;
float wallTop = 6;
float wallZ = -10;

// Game
int score = 0;
bool gameOver = false;
bool failed = false;

int mouseScreenX = 500;
int mouseScreenY = 350;

const float SHOOTER_X = 0.0f;
const float SHOOTER_Y = -0.6f;
const float SHOOTER_Z = 4.5f;

const float BULLET_SPEED = 0.42f;
const float ZOMBIE_SPEED = 0.022f;
const float GUN_ROTATE_ACCEL = 0.26f;
const float GUN_ROTATE_DAMPING = 0.88f;
const float SHOOTER_MAX_LIFE = 100.0f;
const float SHOOTER_CONTACT_DISTANCE = 1.25f;
const int SHOOTER_DAMAGE_COOLDOWN_FRAMES = 18;
const int SHOOTER_MAX_CHANCES = 3;
const int MEDICINE_SPAWN_CHANCE_PERCENT = 12;
const int LIGHT_CYCLE_MS = 15000;
const int SHOOT_COOLDOWN_FRAMES = 9;
const int ZOMBIE_SPAWN_FRAMES = 95;

bool aimLeft = false;
bool aimRight = false;
bool aimUp = false;
bool aimDown = false;

int shootCooldown = 0;
int zombieSpawnTimer = 0;
int shooterDamageCooldown = 0;
int currentLightMode = 0;
int lastLightChangeTimeMs = 0;
float gunYaw = 0.0f;
float gunPitch = 8.0f;
float gunYawVelocity = 0.0f;
float gunPitchVelocity = 0.0f;
int muzzleFlashFrames = 0;
float shooterLife = SHOOTER_MAX_LIFE;
int shooterChances = SHOOTER_MAX_CHANCES;

struct Hole {
    float x, y;
};

Hole holes[20];
bool holesInit = false;

struct Crack {
    float x1, y1, x2, y2;
};

Crack cracks[25];
bool cracksInit = false;

struct Gun {
    float baseX, baseY, baseZ;
    float yaw;
    float pitch;
};

struct Bullet {
    float x, y, z;
    float dx, dy, dz;
    float speed;
};

struct Zombie {
    float x, y, z;
    float speed;
    float radius;
    int type;
    float scale;
};

struct Medicine {
    float x, y, z;
    float radius;
    float bobPhase;
};

Gun shooterGun = { SHOOTER_X, SHOOTER_Y, SHOOTER_Z, 0.0f, 8.0f };
std::vector<Bullet> bullets;
std::vector<Zombie> zombies;
std::vector<Medicine> medicines;

enum ZombieType {
    ZOMBIE_HORROR = 0,
    ZOMBIE_SKELETON = 1,
    ZOMBIE_GIANT = 2,
    ZOMBIE_BLOODY = 3
};

void spawnZombie();
void resetGame();
void shutdownAudio();

float toRadians(float degrees) {
    return degrees * 3.1415926f / 180.0f;
}

#ifdef _WIN32
bool audioReady = false;
#endif

void initAudio() {
#ifdef _WIN32
    MCIERROR shootOpen = mciSendString(TEXT("open \"shoot.wav\" type waveaudio alias shootfx"), NULL, 0, NULL);
    audioReady = (shootOpen == 0);
#endif
}

void playShootSound() {
#ifdef _WIN32
    if (audioReady)
        mciSendString(TEXT("play shootfx from 0"), NULL, 0, NULL);
    else if (!PlaySound(TEXT("shoot.wav"), NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT))
        PlaySound(TEXT("SystemExclamation"), NULL, SND_ALIAS | SND_ASYNC);
#elif defined(__APPLE__)
    system("afplay \"shoot.wav\" >/dev/null 2>&1 &");
#endif
}

void shutdownAudio() {
#ifdef _WIN32
    if (audioReady) {
        mciSendString(TEXT("close shootfx"), NULL, 0, NULL);
        audioReady = false;
    }
#endif
}

// ---------------- TEXT ----------------
void drawText(float x, float y, const char* text) {
    glRasterPos2f(x, y);
    while (*text)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *text++);
}

void initWallDetails() {
    if (!cracksInit) {
        for (int i = 0; i < 25; i++) {
            cracks[i].x1 = wallLeft + (rand() / (float)RAND_MAX) * (wallRight - wallLeft);
            cracks[i].y1 = wallBottom + (rand() / (float)RAND_MAX) * (wallTop - wallBottom);
            cracks[i].x2 = cracks[i].x1 + ((rand() % 100) / 55.0f - 0.9f);
            cracks[i].y2 = cracks[i].y1 + ((rand() % 100) / 85.0f);
        }
        cracksInit = true;
    }

    if (!holesInit) {
        for (int i = 0; i < 20; i++) {
            holes[i].x = wallLeft + 1.2f + (rand() / (float)RAND_MAX) * (wallRight - wallLeft - 2.4f);
            holes[i].y = wallBottom + 0.9f + (rand() / (float)RAND_MAX) * (wallTop - wallBottom - 1.8f);
        }
        holesInit = true;
    }
}

void resetGame() {
    score = 0;
    gameOver = false;
    failed = false;
    shootCooldown = 0;
    zombieSpawnTimer = 0;
    shooterDamageCooldown = 0;
    currentLightMode = 0;
    lastLightChangeTimeMs = glutGet(GLUT_ELAPSED_TIME);
    gunYaw = 0.0f;
    gunPitch = 8.0f;
    gunYawVelocity = 0.0f;
    gunPitchVelocity = 0.0f;
    muzzleFlashFrames = 0;
    shooterLife = SHOOTER_MAX_LIFE;
    shooterChances = SHOOTER_MAX_CHANCES;
    shooterGun.yaw = gunYaw;
    shooterGun.pitch = gunPitch;
    bullets.clear();
    zombies.clear();
    medicines.clear();
}

void updateGunAim() {
    if (aimLeft)
        gunYawVelocity += GUN_ROTATE_ACCEL;
    if (aimRight)
        gunYawVelocity -= GUN_ROTATE_ACCEL;
    if (aimUp)
        gunPitchVelocity += GUN_ROTATE_ACCEL * 0.70f;
    if (aimDown)
        gunPitchVelocity -= GUN_ROTATE_ACCEL * 0.70f;

    gunYawVelocity *= GUN_ROTATE_DAMPING;
    gunPitchVelocity *= GUN_ROTATE_DAMPING;

    gunYaw += gunYawVelocity;
    gunPitch += gunPitchVelocity;

    if (gunYaw > 70.0f)
        gunYaw = 70.0f;
    if (gunYaw < -70.0f)
        gunYaw = -70.0f;
    if (gunPitch > 32.0f)
        gunPitch = 32.0f;
    if (gunPitch < -12.0f)
        gunPitch = -12.0f;

    shooterGun.yaw = gunYaw;
    shooterGun.pitch = gunPitch;
}

void getGunDirection(float& dx, float& dy, float& dz) {
    float yawRad = toRadians(shooterGun.yaw);
    float pitchRad = toRadians(shooterGun.pitch);

    dx = sinf(yawRad) * cosf(pitchRad);
    dy = sinf(pitchRad);
    dz = -cosf(yawRad) * cosf(pitchRad);
}

void getGunTip(float& x, float& y, float& z) {
    float dx, dy, dz;
    getGunDirection(dx, dy, dz);

    x = shooterGun.baseX + dx * 1.35f;
    y = shooterGun.baseY + 1.15f + dy * 0.9f;
    z = shooterGun.baseZ - 0.55f + dz * 1.35f;
}

void fireBullet() {
    if (gameOver || shootCooldown > 0)
        return;

    Bullet bullet;
    getGunTip(bullet.x, bullet.y, bullet.z);
    getGunDirection(bullet.dx, bullet.dy, bullet.dz);
    bullet.speed = BULLET_SPEED;

    bullets.push_back(bullet);
    shootCooldown = SHOOT_COOLDOWN_FRAMES;
    muzzleFlashFrames = 3;
    playShootSound();
}

void spawnZombie() {
    Zombie zombie;
    zombie.y = wallBottom + 0.65f;
    zombie.type = rand() % 4;

    if (zombie.type == ZOMBIE_SKELETON) {
        zombie.scale = 0.60f;
        zombie.speed = ZOMBIE_SPEED + 0.012f + (rand() % 100) / 6000.0f;
        zombie.radius = 0.68f;
    } else if (zombie.type == ZOMBIE_GIANT) {
        zombie.scale = 0.96f;
        zombie.speed = ZOMBIE_SPEED - 0.006f + (rand() % 100) / 7000.0f;
        zombie.radius = 1.05f;
    } else if (zombie.type == ZOMBIE_BLOODY) {
        zombie.scale = 0.74f;
        zombie.speed = ZOMBIE_SPEED + 0.006f + (rand() % 100) / 5500.0f;
        zombie.radius = 0.88f;
    } else {
        zombie.scale = 0.72f;
        zombie.speed = ZOMBIE_SPEED + (rand() % 100) / 5000.0f;
        zombie.radius = 0.85f;
    }

    int side = rand() % 3;
    if (side == 0) {
        zombie.x = wallLeft + 1.5f + (rand() / (float)RAND_MAX) * (wallRight - wallLeft - 3.0f);
        zombie.z = wallZ + 1.5f;
    } else if (side == 1) {
        zombie.x = wallLeft + 0.8f;
        zombie.z = -8.0f + (rand() / (float)RAND_MAX) * 8.0f;
    } else {
        zombie.x = wallRight - 0.8f;
        zombie.z = -8.0f + (rand() / (float)RAND_MAX) * 8.0f;
    }

    zombies.push_back(zombie);

    if ((rand() % 100) < MEDICINE_SPAWN_CHANCE_PERCENT) {
        Medicine medicine;
        medicine.radius = 0.38f;
        medicine.bobPhase = (rand() % 360) * 3.1415926f / 180.0f;
        medicine.x = zombie.x + ((rand() % 2 == 0) ? -1.1f : 1.1f);
        medicine.z = zombie.z + 0.35f;

        if (medicine.x < wallLeft + 1.0f)
            medicine.x = wallLeft + 1.0f;
        if (medicine.x > wallRight - 1.0f)
            medicine.x = wallRight - 1.0f;

        medicine.y = wallBottom + 1.05f;
        medicines.push_back(medicine);
    }
}

void updateBullets() {
    for (size_t i = 0; i < bullets.size();) {
        bullets[i].x += bullets[i].dx * bullets[i].speed;
        bullets[i].y += bullets[i].dy * bullets[i].speed;
        bullets[i].z += bullets[i].dz * bullets[i].speed;

        bool removeBullet = false;

        for (size_t j = 0; j < medicines.size() && !removeBullet; j++) {
            float dx = bullets[i].x - medicines[j].x;
            float dy = bullets[i].y - medicines[j].y;
            float dz = bullets[i].z - medicines[j].z;
            float dist = sqrtf(dx * dx + dy * dy + dz * dz);

            if (dist <= medicines[j].radius + 0.20f) {
                if (shooterChances < SHOOTER_MAX_CHANCES)
                    shooterChances++;
                else if (shooterLife < SHOOTER_MAX_LIFE)
                    shooterLife += 20.0f;

                if (shooterLife > SHOOTER_MAX_LIFE)
                    shooterLife = SHOOTER_MAX_LIFE;

                score += 5;
                medicines.erase(medicines.begin() + j);
                removeBullet = true;
            }
        }

        for (size_t j = 0; j < zombies.size() && !removeBullet; j++) {
            float dx = bullets[i].x - zombies[j].x;
            float dy = bullets[i].y - (zombies[j].y + 1.4f);
            float dz = bullets[i].z - zombies[j].z;
            float dist = sqrtf(dx * dx + dy * dy + dz * dz);

            if (dist <= zombies[j].radius + 0.22f) {
                zombies.erase(zombies.begin() + j);
                removeBullet = true;
                score += 10;
            }
        }

        if (bullets[i].y < wallBottom - 0.5f || bullets[i].y > wallTop + 8.0f ||
            bullets[i].x < wallLeft - 6.0f || bullets[i].x > wallRight + 6.0f ||
            bullets[i].z < wallZ - 4.0f || bullets[i].z > 8.0f) {
            removeBullet = true;
        }

        if (removeBullet)
            bullets.erase(bullets.begin() + i);
        else
            i++;
    }
}

void updateZombies() {
    if (shooterDamageCooldown > 0)
        shooterDamageCooldown--;

    for (size_t i = 0; i < zombies.size(); i++) {
        float dx = SHOOTER_X - zombies[i].x;
        float dz = SHOOTER_Z - zombies[i].z;
        float length = sqrtf(dx * dx + dz * dz);

        if (length > 0.001f) {
            zombies[i].x += (dx / length) * zombies[i].speed;
            zombies[i].z += (dz / length) * zombies[i].speed;
        }

        if (length < SHOOTER_CONTACT_DISTANCE && shooterDamageCooldown == 0) {
            float damage = 7.0f;
            if (zombies[i].type == ZOMBIE_SKELETON)
                damage = 5.0f;
            else if (zombies[i].type == ZOMBIE_GIANT)
                damage = 16.0f;
            else if (zombies[i].type == ZOMBIE_BLOODY)
                damage = 9.0f;

            shooterLife -= damage;
            if (shooterLife < 0.0f)
                shooterLife = 0.0f;

            shooterDamageCooldown = SHOOTER_DAMAGE_COOLDOWN_FRAMES;

            if (shooterLife <= 0.0f) {
                shooterChances--;

                if (shooterChances > 0) {
                    shooterLife = SHOOTER_MAX_LIFE;
                    shooterDamageCooldown = SHOOTER_DAMAGE_COOLDOWN_FRAMES * 2;
                    bullets.clear();
                    zombies.clear();
                    break;
                } else {
                    gameOver = true;
                    failed = true;
                }
            }
        }
    }
}

void updateMedicines() {
    int nowMs = glutGet(GLUT_ELAPSED_TIME);

    for (size_t i = 0; i < medicines.size();) {
        medicines[i].y = wallBottom + 1.05f + sinf(nowMs * 0.004f + medicines[i].bobPhase) * 0.12f;
        medicines[i].z += 0.012f;

        if (medicines[i].z > SHOOTER_Z + 0.8f)
            medicines.erase(medicines.begin() + i);
        else
            i++;
    }
}

void drawBullets() {
    glDisable(GL_LIGHTING);

    for (size_t i = 0; i < bullets.size(); i++) {
        glColor3f(1.0f, 0.85f, 0.22f);
        glPushMatrix();
        glTranslatef(bullets[i].x, bullets[i].y, bullets[i].z);
        glutSolidSphere(0.10f, 10, 10);
        glPopMatrix();

        glColor4f(1.0f, 0.45f, 0.05f, 0.35f);
        glBegin(GL_LINES);
        glVertex3f(bullets[i].x, bullets[i].y, bullets[i].z);
        glVertex3f(bullets[i].x - bullets[i].dx * 0.8f,
                   bullets[i].y - bullets[i].dy * 0.8f,
                   bullets[i].z - bullets[i].dz * 0.8f);
        glEnd();
    }

    glEnable(GL_LIGHTING);
}

void drawMedicines() {
    glDisable(GL_LIGHTING);

    for (size_t i = 0; i < medicines.size(); i++) {
        glPushMatrix();
        glTranslatef(medicines[i].x, medicines[i].y, medicines[i].z);

        glColor3f(0.92f, 0.96f, 1.0f);
        glPushMatrix();
        glScalef(0.45f, 0.28f, 0.22f);
        glutSolidCube(1.0f);
        glPopMatrix();

        glColor3f(0.90f, 0.12f, 0.12f);
        glBegin(GL_QUADS);
        glVertex3f(-0.06f, 0.15f, 0.12f);
        glVertex3f(0.06f, 0.15f, 0.12f);
        glVertex3f(0.06f, -0.15f, 0.12f);
        glVertex3f(-0.06f, -0.15f, 0.12f);

        glVertex3f(-0.16f, 0.05f, 0.12f);
        glVertex3f(0.16f, 0.05f, 0.12f);
        glVertex3f(0.16f, -0.05f, 0.12f);
        glVertex3f(-0.16f, -0.05f, 0.12f);
        glEnd();

        glColor4f(0.20f, 1.0f, 0.30f, 0.25f);
        glutWireSphere(0.38f, 10, 10);

        glPopMatrix();
    }

    glEnable(GL_LIGHTING);
}




// ---------------- FLOOR SHADOW ----------------
void drawRobotShadow(float cx, float cz, float scale) {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glPushMatrix();

    glTranslatef(cx, wallBottom + 0.015f, cz);
    glScalef(1.15f * scale, 0.01f, 0.58f * scale);

    glColor4f(0.05f, 0.08f, 0.12f, 0.18f);
    glBegin(GL_TRIANGLE_FAN);
    glVertex3f(0, 0, 0);

    for (int i = 0; i <= 80; i++) {
        float angle = 2.0f * 3.1416f * i / 80;
        glVertex3f(cos(angle) * 1.15f, 0, sin(angle) * 1.05f);
    }

    glEnd();

    glColor4f(0.0f, 0.0f, 0.0f, 0.28f);

    glBegin(GL_TRIANGLE_FAN);
    glVertex3f(0, 0, 0);

    for (int i = 0; i <= 80; i++) {
        float angle = 2.0f * 3.1416f * i / 80;
        glVertex3f(cos(angle), 0, sin(angle));
    }

    glEnd();

    glPopMatrix();

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

void drawFire(float x, float y, float z) {
    glDisable(GL_LIGHTING);

    for (int i = 0; i < 10; i++) {
        float offset = (rand() % 100) / 500.0f;

        glColor4f(1.0f, 0.3f + offset, 0.0f, 0.7f);

        glPushMatrix();
        glTranslatef(x + offset, y + offset, z);
        glutSolidSphere(0.2 + offset, 10, 10);
        glPopMatrix();
    }

    glEnable(GL_LIGHTING);
}

void drawSandbag(float x, float y, float z) {
    glColor3f(0.6f, 0.55f, 0.4f);

    for (int i = 0; i < 3; i++) {
        glPushMatrix();
        glTranslatef(x + i * 0.5f, y, z);
        glScalef(0.5f, 0.3f, 0.3f);
        glutSolidCube(1.0);
        glPopMatrix();
    }
}

void drawAmmoBox(float x, float y, float z) {
    glColor3f(0.2f, 0.4f, 0.1f);

    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(0.6f, 0.4f, 0.4f);
    glutSolidCube(1.0);
    glPopMatrix();
}

void drawSmoke(float x, float y, float z) {
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);

    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (int i = 0; i < 8; i++) {
        float offset = (rand() % 100) / 300.0f;

        glColor4f(0.3f, 0.3f, 0.3f, 0.2f);

        glPushMatrix();
        glTranslatef(x + offset, y + offset, z);
        glutSolidSphere(0.4 + offset, 10, 10);
        glPopMatrix();
    }

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawGroundPanel(float x, float z, float sx, float sz, float lift) {
    glColor3f(0.22f, 0.24f, 0.28f);
    glBegin(GL_QUADS);
    glNormal3f(0, 1, 0);
    glVertex3f(x - sx, wallBottom + lift, z - sz);
    glVertex3f(x + sx, wallBottom + lift, z - sz);
    glVertex3f(x + sx, wallBottom + lift, z + sz);
    glVertex3f(x - sx, wallBottom + lift, z + sz);
    glEnd();

    glColor3f(0.10f, 0.12f, 0.15f);
    glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP);
    glVertex3f(x - sx, wallBottom + lift + 0.01f, z - sz);
    glVertex3f(x + sx, wallBottom + lift + 0.01f, z - sz);
    glVertex3f(x + sx, wallBottom + lift + 0.01f, z + sz);
    glVertex3f(x - sx, wallBottom + lift + 0.01f, z + sz);
    glEnd();
}

void drawBarrel(float x, float z, float scale, float glow) {
    glPushMatrix();
    glTranslatef(x, wallBottom + 0.65f * scale, z);
    glScalef(scale, scale, scale);

    glColor3f(0.42f, 0.18f + glow, 0.08f);
    glPushMatrix();
    glScalef(0.55f, 1.15f, 0.55f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glColor3f(0.12f, 0.12f, 0.12f);
    for (int i = -1; i <= 1; i++) {
        glPushMatrix();
        glTranslatef(0.0f, i * 0.34f, 0.0f);
        glScalef(0.62f, 0.08f, 0.62f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }
    glPopMatrix();
}

void drawBonePile(float x, float z, float scale) {
    glColor3f(0.82f, 0.80f, 0.72f);
    for (int i = 0; i < 5; i++) {
        float ox = (i - 2) * 0.12f * scale;
        float oz = ((i % 2) ? 0.11f : -0.09f) * scale;
        glPushMatrix();
        glTranslatef(x + ox, wallBottom + 0.08f + i * 0.025f, z + oz);
        glRotatef(i * 32.0f, 0, 1, 0);
        glScalef(0.38f * scale, 0.08f * scale, 0.08f * scale);
        glutSolidCube(1.0f);
        glPopMatrix();
    }

    glPushMatrix();
    glTranslatef(x, wallBottom + 0.16f * scale, z);
    glScalef(0.24f * scale, 0.16f * scale, 0.22f * scale);
    glutSolidSphere(1.0f, 10, 10);
    glPopMatrix();
}

void drawDebrisCluster(float x, float z, float scale) {
    glColor3f(0.26f, 0.24f, 0.22f);
    for (int i = 0; i < 6; i++) {
        float ox = ((i % 3) - 1) * 0.28f * scale;
        float oz = ((i / 3) - 0.5f) * 0.35f * scale;
        glPushMatrix();
        glTranslatef(x + ox, wallBottom + 0.10f + (i % 2) * 0.08f, z + oz);
        glRotatef(18.0f * i, 0, 1, 0);
        glScalef((0.28f + 0.05f * (i % 2)) * scale,
                 (0.20f + 0.04f * (i % 3)) * scale,
                 (0.24f + 0.03f * (i % 2)) * scale);
        glutSolidCube(1.0f);
        glPopMatrix();
    }
}

void drawHazardPosts() {
    for (int side = 0; side < 2; side++) {
        float dir = side == 0 ? -1.0f : 1.0f;
        for (int i = 0; i < 5; i++) {
            float x = dir * 7.8f;
            float z = 3.2f - i * 2.7f;

            glColor3f(0.82f, 0.72f, 0.12f);
            glPushMatrix();
            glTranslatef(x, wallBottom + 0.85f, z);
            glScalef(0.22f, 1.55f, 0.22f);
            glutSolidCube(1.0f);
            glPopMatrix();

            glColor3f(0.08f, 0.08f, 0.08f);
            glPushMatrix();
            glTranslatef(x, wallBottom + 1.05f, z);
            glRotatef(45.0f, 0, 0, 1);
            glScalef(0.26f, 0.24f, 0.26f);
            glutSolidCube(1.0f);
            glPopMatrix();
        }
    }
}

void drawGroundComponents() {
    drawGroundPanel(-7.2f, 2.2f, 1.1f, 0.9f, 0.03f);
    drawGroundPanel(-3.8f, -1.2f, 0.9f, 1.3f, 0.02f);
    drawGroundPanel(1.8f, -3.8f, 1.3f, 0.8f, 0.03f);
    drawGroundPanel(6.1f, -6.8f, 1.0f, 1.1f, 0.02f);
    drawGroundPanel(-6.4f, -7.8f, 1.2f, 0.85f, 0.03f);
    drawGroundPanel(4.6f, 1.4f, 0.8f, 1.25f, 0.02f);

    drawBarrel(-8.1f, -2.4f, 0.95f, 0.03f);
    drawBarrel(-8.6f, -3.4f, 0.78f, 0.00f);
    drawBarrel(8.2f, -4.8f, 0.92f, 0.05f);
    drawBarrel(7.4f, -6.0f, 0.72f, 0.00f);
    drawBarrel(5.6f, 0.3f, 0.82f, 0.02f);

    drawBonePile(-6.8f, -1.1f, 1.0f);
    drawBonePile(6.7f, -8.1f, 1.15f);
    drawBonePile(2.8f, -6.4f, 0.85f);
    drawBonePile(-2.6f, -4.9f, 0.92f);

    drawDebrisCluster(-7.0f, -5.2f, 1.0f);
    drawDebrisCluster(-4.3f, -8.0f, 0.95f);
    drawDebrisCluster(3.6f, -2.3f, 1.15f);
    drawDebrisCluster(7.2f, -1.3f, 0.90f);
    drawDebrisCluster(0.0f, -8.4f, 1.10f);

    drawHazardPosts();
}

void drawDeadTree(float x, float z, float scale, float lean) {
    glPushMatrix();
    glTranslatef(x, wallBottom, z);
    glRotatef(lean, 0, 0, 1);

    glColor3f(0.18f, 0.12f, 0.08f);
    glPushMatrix();
    glTranslatef(0.0f, 1.6f * scale, 0.0f);
    glScalef(0.26f * scale, 3.2f * scale, 0.26f * scale);
    glutSolidCube(1.0f);
    glPopMatrix();

    for (int side = -1; side <= 1; side += 2) {
        glPushMatrix();
        glTranslatef(side * 0.45f * scale, 2.35f * scale, 0.0f);
        glRotatef(side * 38.0f, 0, 0, 1);
        glScalef(0.14f * scale, 1.55f * scale, 0.14f * scale);
        glutSolidCube(1.0f);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(side * 0.72f * scale, 3.05f * scale, 0.0f);
        glRotatef(side * 74.0f, 0, 0, 1);
        glScalef(0.10f * scale, 0.85f * scale, 0.10f * scale);
        glutSolidCube(1.0f);
        glPopMatrix();
    }

    glPushMatrix();
    glTranslatef(0.0f, 3.2f * scale, 0.0f);
    glRotatef(-12.0f, 0, 0, 1);
    glScalef(0.12f * scale, 1.1f * scale, 0.12f * scale);
    glutSolidCube(1.0f);
    glPopMatrix();
    glPopMatrix();
}

void drawSideTorch(float x, float z, float scale) {
    glColor3f(0.12f, 0.12f, 0.12f);
    glPushMatrix();
    glTranslatef(x, wallBottom + 0.9f * scale, z);
    glScalef(0.12f * scale, 1.8f * scale, 0.12f * scale);
    glutSolidCube(1.0f);
    glPopMatrix();

    glColor3f(0.28f, 0.18f, 0.08f);
    glPushMatrix();
    glTranslatef(x, wallBottom + 1.8f * scale, z);
    glScalef(0.32f * scale, 0.14f * scale, 0.32f * scale);
    glutSolidCube(1.0f);
    glPopMatrix();

    drawFire(x - 0.12f * scale, wallBottom + 1.92f * scale, z - 0.08f * scale);
}

void drawSideScenery(float leftEdge, float rightEdge) {
    float leftBand = leftEdge + 3.0f;
    float rightBand = rightEdge - 3.0f;

    for (int i = 0; i < 8; i++) {
        float z = 8.0f - i * 4.6f;
        float leftOffset = (i % 2 == 0) ? 0.0f : 1.1f;
        float rightOffset = (i % 2 == 0) ? 0.9f : -0.2f;

        drawDeadTree(leftBand + leftOffset, z, 0.95f + (i % 3) * 0.10f, -8.0f + i * 2.5f);
        drawDeadTree(rightBand + rightOffset, z - 1.0f, 1.00f + (i % 2) * 0.14f, 7.0f - i * 2.0f);

        if (i < 6) {
            drawBonePile(leftBand + 1.2f, z - 1.8f, 0.85f + (i % 2) * 0.10f);
            drawDebrisCluster(rightBand - 1.0f, z - 2.1f, 0.88f + (i % 3) * 0.08f);
        }
    }

    for (int i = 0; i < 5; i++) {
        float z = 5.0f - i * 6.1f;
        drawSideTorch(leftBand + 0.6f, z, 0.95f);
        drawSideTorch(rightBand - 0.5f, z - 1.2f, 0.95f);
    }

    for (int i = 0; i < 6; i++) {
        float z = 6.5f - i * 5.0f;
        drawGroundPanel(leftBand + 1.6f, z, 0.85f, 0.85f, 0.02f);
        drawGroundPanel(rightBand - 1.5f, z - 0.9f, 0.95f, 0.72f, 0.02f);
        drawBarrel(leftBand + 0.3f, z - 1.3f, 0.72f, 0.00f);
        drawBarrel(rightBand - 0.2f, z - 2.0f, 0.78f, 0.02f);
    }
}

void setupLight() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_COLOR_MATERIAL);
    glEnable(GL_NORMALIZE);

    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    GLfloat lightPos[] = { 5.0f, 10.5f, 6.0f, 1.0f };
    GLfloat fillPos[] = { -8.0f, 7.0f, -2.0f, 1.0f };
    GLfloat diffuse[] = { 0.95f, 0.95f, 0.90f, 1.0f };
    GLfloat ambient[] = { 0.48f, 0.50f, 0.54f, 1.0f };
    GLfloat fillDiffuse[] = { 0.26f, 0.34f, 0.45f, 1.0f };
    GLfloat fillAmbient[] = { 0.10f, 0.12f, 0.16f, 1.0f };
    float clearR = 0.30f;
    float clearG = 0.38f;
    float clearB = 0.50f;

    if (currentLightMode == 1) {
        diffuse[0] = 0.48f; diffuse[1] = 0.72f; diffuse[2] = 0.96f;
        ambient[0] = 0.22f; ambient[1] = 0.28f; ambient[2] = 0.40f;
        fillDiffuse[0] = 0.18f; fillDiffuse[1] = 0.50f; fillDiffuse[2] = 0.62f;
        fillAmbient[0] = 0.06f; fillAmbient[1] = 0.12f; fillAmbient[2] = 0.18f;
        clearR = 0.14f; clearG = 0.22f; clearB = 0.34f;
    } else if (currentLightMode == 2) {
        diffuse[0] = 0.98f; diffuse[1] = 0.52f; diffuse[2] = 0.26f;
        ambient[0] = 0.38f; ambient[1] = 0.20f; ambient[2] = 0.14f;
        fillDiffuse[0] = 0.62f; fillDiffuse[1] = 0.18f; fillDiffuse[2] = 0.12f;
        fillAmbient[0] = 0.16f; fillAmbient[1] = 0.06f; fillAmbient[2] = 0.05f;
        lightPos[0] = -4.0f; lightPos[1] = 9.0f; lightPos[2] = 5.0f;
        clearR = 0.28f; clearG = 0.16f; clearB = 0.14f;
    } else if (currentLightMode == 3) {
        diffuse[0] = 0.78f; diffuse[1] = 0.98f; diffuse[2] = 0.66f;
        ambient[0] = 0.32f; ambient[1] = 0.40f; ambient[2] = 0.24f;
        fillDiffuse[0] = 0.20f; fillDiffuse[1] = 0.70f; fillDiffuse[2] = 0.24f;
        fillAmbient[0] = 0.08f; fillAmbient[1] = 0.18f; fillAmbient[2] = 0.08f;
        fillPos[0] = 8.0f; fillPos[1] = 6.5f; fillPos[2] = -1.0f;
        clearR = 0.18f; clearG = 0.26f; clearB = 0.16f;
    }

    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuse);
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);

    glLightfv(GL_LIGHT1, GL_POSITION, fillPos);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, fillDiffuse);
    glLightfv(GL_LIGHT1, GL_AMBIENT, fillAmbient);

    glClearColor(clearR, clearG, clearB, 1.0f);
}




// ---------------- ROBOT TARGET ----------------
void drawHorrorZombieBody() {
    glColor3f(0.15f, 0.25f, 0.1f);
    glPushMatrix();
    glScalef(1.5f, 2.0f, 0.8f);
    glutSolidCube(1.0);
    glPopMatrix();

    glColor3f(0.3f, 0.0f, 0.0f);
    glPushMatrix();
    glTranslatef(0.0f, 0.2f, 0.41f);
    glScalef(0.6f, 0.8f, 0.1f);
    glutSolidCube(1.0);
    glPopMatrix();

    glColor3f(0.4f, 0.4f, 0.3f);
    for (int i = 0; i < 4; i++) {
        glPushMatrix();
        glTranslatef(0.0f, 0.7f - i * 0.5f, -0.5f);
        glRotatef(-110, 1, 0, 0);
        glutSolidCone(0.2, 0.8, 10, 10);
        glPopMatrix();
    }

    glPushMatrix();
    glTranslatef(0.0f, 1.6f, 0.2f);
    glRotatef(15, 1, 0, 0);

    glColor3f(0.25f, 0.45f, 0.2f);
    glPushMatrix();
    glScalef(0.8f, 0.9f, 0.8f);
    glutSolidSphere(0.7, 20, 20);
    glPopMatrix();

    for (float i = -1; i <= 1; i += 2) {
        glPushMatrix();
        glColor3f(0.0f, 0.0f, 0.0f);
        glTranslatef(i * 0.25f, 0.2f, 0.5f);
        glutSolidSphere(0.15, 10, 10);
        glColor3f(1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, 0.0f, 0.05f);
        glutSolidSphere(0.05f, 8, 8);
        glPopMatrix();
    }

    glColor3f(0.2f, 0.4f, 0.15f);
    glPushMatrix();
    glTranslatef(0.0f, -0.4f, 0.3f);
    glRotatef(30, 1, 0, 0);
    glScalef(0.7f, 0.3f, 0.6f);
    glutSolidCube(1.0);
    glPopMatrix();

    glColor3f(0.9f, 0.9f, 0.8f);
    for (float i = -0.3f; i <= 0.3f; i += 0.2f) {
        glPushMatrix();
        glTranslatef(i, -0.3f, 0.6f);
        glutSolidSphere(0.06f, 6, 6);
        glPopMatrix();
    }
    glPopMatrix();

    glColor3f(0.25f, 0.45f, 0.2f);
    glPushMatrix();
    glTranslatef(-1.1f, 0.5f, 0.0f);
    glRotatef(15, 0, 0, 1);
    glScalef(0.3f, 1.8f, 0.3f);
    glutSolidCube(1.0);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(1.2f, 0.6f, 0.1f);
    glRotatef(-20, 0, 1, 0);

    glColor3f(0.2f, 0.4f, 0.15f);
    glPushMatrix();
    glScalef(0.8f, 1.2f, 0.8f);
    glutSolidSphere(0.6, 12, 12);
    glPopMatrix();

    glTranslatef(0.0f, -1.0f, 0.2f);
    glPushMatrix();
    glScalef(0.6f, 1.0f, 0.6f);
    glutSolidCube(1.0);
    glPopMatrix();

    glColor3f(0.1f, 0.1f, 0.1f);
    for (int i = -1; i <= 1; i++) {
        glPushMatrix();
        glTranslatef(i * 0.25f, -0.6f, 0.2f);
        glRotatef(100, 1, 0, 0);
        glutSolidCone(0.15, 0.7, 8, 8);
        glPopMatrix();
    }
    glPopMatrix();

    glColor3f(0.1f, 0.2f, 0.1f);
    glPushMatrix();
    glTranslatef(-0.6f, -1.5f, 0.0f);
    glScalef(0.6f, 1.5f, 0.6f);
    glutSolidCube(1.0);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.7f, -1.5f, 0.1f);
    glRotatef(-15, 0, 0, 1);
    glScalef(0.7f, 1.5f, 0.7f);
    glutSolidCube(1.0);
    glPopMatrix();
}

void drawSkeletonZombieBody() {
    glColor3f(0.86f, 0.84f, 0.78f);
    glPushMatrix();
    glScalef(0.48f, 1.7f, 0.32f);
    glutSolidCube(1.0f);
    glPopMatrix();

    for (int i = -1; i <= 1; i += 2) {
        glPushMatrix();
        glTranslatef(i * 0.24f, 0.15f, 0.0f);
        glScalef(0.08f, 1.5f, 0.08f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }

    glColor3f(0.72f, 0.12f, 0.12f);
    for (int i = -1; i <= 1; i += 2) {
        glPushMatrix();
        glTranslatef(i * 0.28f, 0.22f, 0.18f);
        glRotatef(80, 0, 0, 1);
        glutSolidCone(0.05f, 0.45f, 8, 8);
        glPopMatrix();
    }

    glColor3f(0.92f, 0.90f, 0.84f);
    glPushMatrix();
    glTranslatef(0.0f, 1.45f, 0.14f);
    glScalef(0.75f, 0.85f, 0.75f);
    glutSolidSphere(0.52f, 18, 18);
    glPopMatrix();

    glColor3f(0.05f, 0.05f, 0.05f);
    for (int i = -1; i <= 1; i += 2) {
        glPushMatrix();
        glTranslatef(i * 0.16f, 1.53f, 0.44f);
        glutSolidSphere(0.08f, 8, 8);
        glPopMatrix();
    }

    glColor3f(0.9f, 0.9f, 0.84f);
    glPushMatrix();
    glTranslatef(0.0f, 1.12f, 0.32f);
    glScalef(0.32f, 0.12f, 0.18f);
    glutSolidCube(1.0f);
    glPopMatrix();

    for (int side = -1; side <= 1; side += 2) {
        glColor3f(0.84f, 0.82f, 0.76f);
        glPushMatrix();
        glTranslatef(side * 0.52f, 0.45f, 0.0f);
        glRotatef(side * 22.0f, 0, 0, 1);
        glScalef(0.14f, 1.5f, 0.14f);
        glutSolidCube(1.0f);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(side * 0.22f, -1.15f, 0.0f);
        glRotatef(side * 8.0f, 0, 0, 1);
        glScalef(0.16f, 1.7f, 0.16f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }
}

void drawGiantZombieBody() {
    glColor3f(0.18f, 0.12f, 0.08f);
    glPushMatrix();
    glScalef(1.9f, 2.5f, 1.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glColor3f(0.55f, 0.06f, 0.06f);
    glPushMatrix();
    glTranslatef(0.0f, 0.35f, 0.56f);
    glScalef(0.9f, 1.2f, 0.12f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glColor3f(0.36f, 0.42f, 0.18f);
    glPushMatrix();
    glTranslatef(0.0f, 2.0f, 0.22f);
    glScalef(1.1f, 1.1f, 0.95f);
    glutSolidSphere(0.72f, 20, 20);
    glPopMatrix();

    glColor3f(1.0f, 0.28f, 0.12f);
    for (int i = -1; i <= 1; i += 2) {
        glPushMatrix();
        glTranslatef(i * 0.25f, 2.12f, 0.72f);
        glutSolidSphere(0.12f, 8, 8);
        glPopMatrix();
    }

    for (int side = -1; side <= 1; side += 2) {
        glColor3f(0.22f, 0.18f, 0.10f);
        glPushMatrix();
        glTranslatef(side * 1.35f, 0.55f, 0.12f);
        glRotatef(side * -12.0f, 0, 0, 1);
        glScalef(0.55f, 2.2f, 0.55f);
        glutSolidCube(1.0f);
        glPopMatrix();

        glColor3f(0.10f, 0.10f, 0.10f);
        glPushMatrix();
        glTranslatef(side * 1.55f, -1.0f, 0.45f);
        glRotatef(100.0f, 1, 0, 0);
        glutSolidCone(0.18f, 0.95f, 8, 8);
        glPopMatrix();

        glColor3f(0.20f, 0.16f, 0.12f);
        glPushMatrix();
        glTranslatef(side * 0.62f, -1.95f, 0.0f);
        glScalef(0.78f, 1.95f, 0.72f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }
}

void drawBloodyZombieBody() {
    glColor3f(0.30f, 0.04f, 0.05f);
    glPushMatrix();
    glScalef(1.35f, 1.95f, 0.75f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glColor3f(0.62f, 0.08f, 0.08f);
    glPushMatrix();
    glTranslatef(0.0f, 0.25f, 0.40f);
    glScalef(0.68f, 0.95f, 0.1f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glColor3f(0.58f, 0.44f, 0.38f);
    glPushMatrix();
    glTranslatef(0.0f, 1.65f, 0.18f);
    glScalef(0.85f, 0.95f, 0.8f);
    glutSolidSphere(0.62f, 18, 18);
    glPopMatrix();

    glColor3f(0.95f, 0.10f, 0.10f);
    glPushMatrix();
    glTranslatef(-0.24f, 1.7f, 0.52f);
    glutSolidSphere(0.10f, 8, 8);
    glPopMatrix();

    glColor3f(0.05f, 0.05f, 0.05f);
    glPushMatrix();
    glTranslatef(0.18f, 1.66f, 0.50f);
    glutSolidSphere(0.09f, 8, 8);
    glPopMatrix();

    glColor3f(0.35f, 0.02f, 0.02f);
    glPushMatrix();
    glTranslatef(0.0f, 1.24f, 0.46f);
    glRotatef(22.0f, 1, 0, 0);
    glScalef(0.42f, 0.16f, 0.22f);
    glutSolidCube(1.0f);
    glPopMatrix();

    for (int side = -1; side <= 1; side += 2) {
        glColor3f(0.48f, 0.10f, 0.10f);
        glPushMatrix();
        glTranslatef(side * 0.95f, 0.48f, side * 0.04f);
        glRotatef(side * 28.0f, 0, 0, 1);
        glScalef(0.28f, 1.7f, 0.28f);
        glutSolidCube(1.0f);
        glPopMatrix();

        glColor3f(0.28f, 0.03f, 0.03f);
        glPushMatrix();
        glTranslatef(side * 0.52f, -1.45f, 0.0f);
        glRotatef(side * -10.0f, 0, 0, 1);
        glScalef(0.56f, 1.55f, 0.56f);
        glutSolidCube(1.0f);
        glPopMatrix();
    }

    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.85f, 0.04f, 0.04f, 0.55f);
    glBegin(GL_TRIANGLES);
    glVertex3f(-0.12f, 0.8f, 0.48f);
    glVertex3f(0.10f, 0.8f, 0.48f);
    glVertex3f(-0.02f, -0.65f, 0.62f);
    glEnd();
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawZombie3D(const Zombie& zombie) {
    glPushMatrix();

    float angleToShooter = atan2f(SHOOTER_X - zombie.x, SHOOTER_Z - zombie.z) * 180.0f / 3.1415926f;

    glTranslatef(zombie.x, wallBottom + 1.0f, zombie.z);
    glRotatef(angleToShooter, 0, 1, 0);
    glRotatef(5, 1, 0, 0); // Slight forward slouch
    glScalef(zombie.scale, zombie.scale, zombie.scale);

    if (zombie.type == ZOMBIE_SKELETON)
        drawSkeletonZombieBody();
    else if (zombie.type == ZOMBIE_GIANT)
        drawGiantZombieBody();
    else if (zombie.type == ZOMBIE_BLOODY)
        drawBloodyZombieBody();
    else
        drawHorrorZombieBody();

    glPopMatrix();
}

void drawGun() {
    glPushMatrix();
    glTranslatef(shooterGun.baseX, shooterGun.baseY + 1.25f, shooterGun.baseZ - 0.10f);
    glRotatef(shooterGun.yaw, 0, 1, 0);
    glRotatef(-shooterGun.pitch, 1, 0, 0);

    glColor3f(0.18f, 0.18f, 0.20f);
    glPushMatrix();
    glScalef(0.45f, 0.25f, 1.8f);
    glutSolidCube(1.0);
    glPopMatrix();

    glColor3f(0.30f, 0.32f, 0.35f);
    glPushMatrix();
    glTranslatef(0.0f, 0.08f, 0.9f);
    glScalef(0.20f, 0.16f, 0.85f);
    glutSolidCube(1.0);
    glPopMatrix();

    glColor3f(0.08f, 0.08f, 0.08f);
    glPushMatrix();
    glTranslatef(0.0f, -0.25f, -0.25f);
    glRotatef(25.0f, 1, 0, 0);
    glScalef(0.18f, 0.65f, 0.24f);
    glutSolidCube(1.0);
    glPopMatrix();

    glColor3f(0.52f, 0.28f, 0.15f);
    glPushMatrix();
    glTranslatef(0.0f, -0.33f, -0.38f);
    glRotatef(25.0f, 1, 0, 0);
    glScalef(0.22f, 0.55f, 0.28f);
    glutSolidCube(1.0);
    glPopMatrix();

    glColor3f(0.12f, 0.12f, 0.14f);
    glPushMatrix();
    glTranslatef(0.0f, 0.18f, -0.35f);
    glScalef(0.30f, 0.18f, 0.55f);
    glutSolidCube(1.0);
    glPopMatrix();

    if (muzzleFlashFrames > 0) {
        glDisable(GL_LIGHTING);
        glColor4f(1.0f, 0.78f, 0.16f, 0.85f);
        glPushMatrix();
        glTranslatef(0.0f, 0.02f, 1.28f);
        glRotatef(90.0f, 1, 0, 0);
        glutSolidCone(0.22f, 0.62f, 8, 8);
        glPopMatrix();

        glColor4f(1.0f, 0.95f, 0.65f, 0.55f);
        glPushMatrix();
        glTranslatef(0.0f, 0.02f, 1.48f);
        glutSolidSphere(0.12f, 8, 8);
        glPopMatrix();
        glEnable(GL_LIGHTING);
    }

    glPopMatrix();
}

void drawShooter() {
    glPushMatrix();
    glTranslatef(SHOOTER_X, wallBottom + 0.6f, SHOOTER_Z);
    glScalef(1.18f, 1.18f, 1.18f);

    glColor3f(0.09f, 0.11f, 0.15f);
    glPushMatrix();
    glTranslatef(0.0f, 1.20f, 0.0f);
    glScalef(1.1f, 1.6f, 0.65f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glColor3f(0.20f, 0.16f, 0.13f);
    glPushMatrix();
    glTranslatef(0.0f, 2.24f, -0.05f);
    glutSolidSphere(0.38f, 18, 18);
    glPopMatrix();

    glColor3f(0.08f, 0.09f, 0.11f);
    glPushMatrix();
    glTranslatef(0.0f, 2.42f, -0.02f);
    glScalef(0.82f, 0.45f, 0.82f);
    glutSolidSphere(0.38f, 18, 18);
    glPopMatrix();

    glColor3f(0.14f, 0.16f, 0.18f);
    glPushMatrix();
    glTranslatef(-0.32f, 0.30f, 0.0f);
    glScalef(0.34f, 1.18f, 0.34f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.32f, 0.30f, 0.0f);
    glScalef(0.34f, 1.18f, 0.34f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glColor3f(0.20f, 0.16f, 0.13f);
    glPushMatrix();
    glTranslatef(-0.58f, 1.40f, -0.10f);
    glRotatef(-36.0f, 0, 0, 1);
    glScalef(0.22f, 1.10f, 0.22f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.58f, 1.40f, -0.10f);
    glRotatef(36.0f, 0, 0, 1);
    glScalef(0.22f, 1.10f, 0.22f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPopMatrix();
}

void drawShootingWall() {
    glDisable(GL_LIGHTING);

    // Steel wall base
    glBegin(GL_QUADS);
    glColor3f(0.18f, 0.20f, 0.24f);
    glVertex3f(wallLeft, wallBottom, wallZ);
    glVertex3f(wallRight, wallBottom, wallZ);
    glColor3f(0.28f, 0.31f, 0.36f);
    glVertex3f(wallRight, wallTop, wallZ);
    glVertex3f(wallLeft, wallTop, wallZ);
    glEnd();

    // Vertical armored panels
    for (float x = wallLeft; x < wallRight; x += 2.5f) {
        float panelRight = x + 2.2f;
        glBegin(GL_QUADS);
        glColor3f(0.24f, 0.26f, 0.30f);
        glVertex3f(x, wallBottom, wallZ + 0.01f);
        glVertex3f(panelRight, wallBottom, wallZ + 0.01f);
        glColor3f(0.34f, 0.36f, 0.40f);
        glVertex3f(panelRight, wallTop, wallZ + 0.01f);
        glVertex3f(x, wallTop, wallZ + 0.01f);
        glEnd();
    }

    // Panel seams
    glLineWidth(2.0f);
    glColor3f(0.10f, 0.12f, 0.15f);
    glBegin(GL_LINES);
    for (float x = wallLeft + 2.3f; x < wallRight; x += 2.5f) {
        glVertex3f(x, wallBottom, wallZ + 0.02f);
        glVertex3f(x, wallTop, wallZ + 0.02f);
    }
    glEnd();

    // Yellow-black warning stripe band
    float stripeBottom = wallBottom + 0.55f;
    float stripeTop = stripeBottom + 0.55f;
    for (float x = wallLeft; x < wallRight; x += 1.2f) {
        if (static_cast<int>((x - wallLeft) / 1.2f) % 2 == 0)
            glColor3f(0.95f, 0.78f, 0.12f);
        else
            glColor3f(0.10f, 0.10f, 0.10f);

        glBegin(GL_QUADS);
        glVertex3f(x, stripeBottom, wallZ + 0.03f);
        glVertex3f(x + 1.2f, stripeBottom, wallZ + 0.03f);
        glVertex3f(x + 1.2f, stripeTop, wallZ + 0.03f);
        glVertex3f(x, stripeTop, wallZ + 0.03f);
        glEnd();
    }

    // Metal header band
    glBegin(GL_QUADS);
    glColor3f(0.09f, 0.10f, 0.12f);
    glVertex3f(wallLeft, wallTop - 0.8f, wallZ + 0.025f);
    glVertex3f(wallRight, wallTop - 0.8f, wallZ + 0.025f);
    glColor3f(0.16f, 0.17f, 0.20f);
    glVertex3f(wallRight, wallTop - 0.2f, wallZ + 0.025f);
    glVertex3f(wallLeft, wallTop - 0.2f, wallZ + 0.025f);
    glEnd();

    // Shooting lane markers
    glColor3f(0.80f, 0.18f, 0.16f);
    for (float x = wallLeft + 2.0f; x <= wallRight - 2.0f; x += 4.0f) {
        glBegin(GL_QUADS);
        glVertex3f(x - 0.12f, wallBottom + 1.2f, wallZ + 0.035f);
        glVertex3f(x + 0.12f, wallBottom + 1.2f, wallZ + 0.035f);
        glVertex3f(x + 0.12f, wallTop - 1.4f, wallZ + 0.035f);
        glVertex3f(x - 0.12f, wallTop - 1.4f, wallZ + 0.035f);
        glEnd();
    }

    // Fixed cracks for worn combat look
    glLineWidth(1.4f);
    glColor3f(0.12f, 0.10f, 0.10f);
    glBegin(GL_LINES);
    for (int i = 0; i < 25; i++) {
        glVertex3f(cracks[i].x1, cracks[i].y1, wallZ + 0.04f);
        glVertex3f(cracks[i].x2, cracks[i].y2, wallZ + 0.04f);
    }
    glEnd();

    glEnable(GL_LIGHTING);
}

void drawHorrorSky() {
    glDisable(GL_LIGHTING);
    glDepthMask(GL_FALSE);

    // Full storm sky shell with brighter gameplay-friendly contrast
    glBegin(GL_QUADS);

    // Back sky
    glColor3f(0.18f, 0.27f, 0.42f);
    glVertex3f(-34.0f, 22.0f, -34.0f);
    glVertex3f(34.0f, 22.0f, -34.0f);
    glColor3f(0.08f, 0.22f, 0.30f);
    glVertex3f(34.0f, 2.5f, -34.0f);
    glVertex3f(-34.0f, 2.5f, -34.0f);

    // Left sky wing
    glColor3f(0.16f, 0.24f, 0.38f);
    glVertex3f(-34.0f, 22.0f, 8.0f);
    glVertex3f(-34.0f, 22.0f, -34.0f);
    glColor3f(0.06f, 0.18f, 0.26f);
    glVertex3f(-34.0f, 2.5f, -34.0f);
    glVertex3f(-34.0f, 2.5f, 8.0f);

    // Right sky wing
    glColor3f(0.16f, 0.24f, 0.38f);
    glVertex3f(34.0f, 22.0f, -34.0f);
    glVertex3f(34.0f, 22.0f, 8.0f);
    glColor3f(0.06f, 0.18f, 0.26f);
    glVertex3f(34.0f, 2.5f, 8.0f);
    glVertex3f(34.0f, 2.5f, -34.0f);

    // Overhead sky/upper fog
    glColor3f(0.10f, 0.16f, 0.30f);
    glVertex3f(-34.0f, 22.0f, 8.0f);
    glVertex3f(34.0f, 22.0f, 8.0f);
    glColor3f(0.14f, 0.20f, 0.34f);
    glVertex3f(34.0f, 22.0f, -34.0f);
    glVertex3f(-34.0f, 22.0f, -34.0f);

    glEnd();

    // Main sky gradient
    glBegin(GL_QUADS);
    glColor3f(0.13f, 0.20f, 0.36f);
    glVertex3f(-30.0f, 18.0f, -28.0f);
    glVertex3f(30.0f, 18.0f, -28.0f);
    glColor3f(0.12f, 0.32f, 0.36f);
    glVertex3f(30.0f, 4.5f, -28.0f);
    glVertex3f(-30.0f, 4.5f, -28.0f);
    glEnd();

    // Horizon glow for contrast
    glBegin(GL_QUADS);
    glColor4f(0.12f, 0.50f, 0.50f, 0.72f);
    glVertex3f(-28.0f, 6.0f, -27.5f);
    glVertex3f(28.0f, 6.0f, -27.5f);
    glColor4f(0.07f, 0.16f, 0.24f, 0.0f);
    glVertex3f(28.0f, 9.5f, -27.5f);
    glVertex3f(-28.0f, 9.5f, -27.5f);
    glEnd();

    // Cold moon
    glColor3f(0.88f, 0.93f, 0.98f);
    glPushMatrix();
    glTranslatef(8.5f, 12.5f, -26.5f);
    glScalef(1.4f, 1.4f, 0.2f);
    glutSolidSphere(1.0, 26, 26);
    glPopMatrix();

    glColor3f(0.50f, 0.56f, 0.62f);
    glPushMatrix();
    glTranslatef(8.9f, 12.8f, -26.3f);
    glScalef(0.42f, 0.42f, 0.1f);
    glutSolidSphere(1.0, 12, 12);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(7.8f, 11.9f, -26.3f);
    glScalef(0.25f, 0.25f, 0.1f);
    glutSolidSphere(1.0, 12, 12);
    glPopMatrix();

    // Layered storm cloud bands
    for (int band = 0; band < 3; band++) {
        float baseY = 9.5f + band * 1.8f;
        float baseZ = -27.0f + band * 0.2f;
        for (int i = 0; i < 9; i++) {
            float cx = -22.0f + i * 5.4f + (band % 2 == 0 ? 0.0f : 1.5f);
            float sx = 2.6f - band * 0.35f;
            float sy = 0.7f + band * 0.18f;
            glColor4f(0.16f + band * 0.03f, 0.20f + band * 0.02f, 0.28f, 0.72f);
            glBegin(GL_QUADS);
            glVertex3f(cx - sx, baseY - sy, baseZ);
            glVertex3f(cx + sx, baseY - sy, baseZ);
            glColor4f(0.28f, 0.34f, 0.42f, 0.24f);
            glVertex3f(cx + sx + 0.8f, baseY + sy, baseZ);
            glVertex3f(cx - sx - 0.8f, baseY + sy, baseZ);
            glEnd();
        }
    }

    // Aurora-like energy strips to make the sky more game-friendly
    for (int strip = 0; strip < 3; strip++) {
        float center = -10.0f + strip * 10.0f;
        glBegin(GL_QUADS);
        glColor4f(0.20f, 0.85f, 0.78f, 0.18f);
        glVertex3f(center - 2.8f, 16.2f, -27.0f);
        glVertex3f(center + 2.8f, 16.2f, -27.0f);
        glColor4f(0.08f, 0.35f, 0.55f, 0.02f);
        glVertex3f(center + 1.2f, 8.5f, -26.6f);
        glVertex3f(center - 1.2f, 8.5f, -26.6f);
        glEnd();
    }

    // Lightning tears in the sky
    glLineWidth(3.0f);
    glColor3f(0.85f, 0.95f, 1.0f);
    glBegin(GL_LINES);
    glVertex3f(-13.0f, 15.0f, -26.8f);
    glVertex3f(-11.9f, 13.1f, -26.8f);
    glVertex3f(-11.9f, 13.1f, -26.8f);
    glVertex3f(-12.8f, 11.8f, -26.8f);
    glVertex3f(-12.8f, 11.8f, -26.8f);
    glVertex3f(-11.2f, 10.0f, -26.8f);

    glVertex3f(15.5f, 14.2f, -26.9f);
    glVertex3f(14.6f, 12.8f, -26.9f);
    glVertex3f(14.6f, 12.8f, -26.9f);
    glVertex3f(15.3f, 11.5f, -26.9f);
    glVertex3f(15.3f, 11.5f, -26.9f);
    glVertex3f(13.9f, 9.6f, -26.9f);
    glEnd();

    // Bats
    glLineWidth(2.0f);
    glColor3f(0.02f, 0.02f, 0.02f);
    glBegin(GL_LINES);
    for (int i = 0; i < 7; i++) {
        float x = -7.0f + i * 2.8f;
        float y = 11.8f + (i % 3) * 0.6f;
        glVertex3f(x - 0.45f, y, -26.2f);
        glVertex3f(x, y + 0.22f, -26.2f);
        glVertex3f(x, y + 0.22f, -26.2f);
        glVertex3f(x + 0.45f, y, -26.2f);
    }
    glEnd();

    // Distant skyline silhouettes
    glColor3f(0.12f, 0.14f, 0.18f);
    glBegin(GL_QUADS);
    glVertex3f(-26.0f, 4.5f, -26.0f);
    glVertex3f(-22.0f, 4.5f, -26.0f);
    glVertex3f(-22.0f, 9.0f, -26.0f);
    glVertex3f(-26.0f, 9.0f, -26.0f);

    glVertex3f(20.5f, 4.5f, -26.0f);
    glVertex3f(24.2f, 4.5f, -26.0f);
    glVertex3f(24.2f, 9.5f, -26.0f);
    glVertex3f(20.5f, 9.5f, -26.0f);
    glEnd();

    glBegin(GL_TRIANGLES);
    glVertex3f(-24.0f, 11.0f, -26.0f);
    glVertex3f(-26.5f, 8.9f, -26.0f);
    glVertex3f(-21.5f, 8.9f, -26.0f);

    glVertex3f(22.4f, 11.8f, -26.0f);
    glVertex3f(19.9f, 9.3f, -26.0f);
    glVertex3f(24.9f, 9.3f, -26.0f);
    glEnd();

    for (int i = 0; i < 9; i++) {
        float gx = -19.0f + i * 4.7f;
        glBegin(GL_QUADS);
        glVertex3f(gx - 0.08f, 4.5f, -25.8f);
        glVertex3f(gx + 0.08f, 4.5f, -25.8f);
        glVertex3f(gx + 0.08f, 5.5f + (i % 2) * 0.35f, -25.8f);
        glVertex3f(gx - 0.08f, 5.5f + (i % 2) * 0.35f, -25.8f);
        glEnd();

        glBegin(GL_QUADS);
        glVertex3f(gx - 0.32f, 5.0f, -25.8f);
        glVertex3f(gx + 0.32f, 5.0f, -25.8f);
        glVertex3f(gx + 0.32f, 5.18f, -25.8f);
        glVertex3f(gx - 0.32f, 5.18f, -25.8f);
        glEnd();
    }

    // Twisted dead trees
    glColor3f(0.16f, 0.12f, 0.10f);
    glLineWidth(4.0f);
    glBegin(GL_LINES);
    glVertex3f(-16.0f, 4.5f, -25.4f);
    glVertex3f(-16.0f, 8.8f, -25.4f);
    glVertex3f(-16.0f, 7.3f, -25.4f);
    glVertex3f(-17.2f, 8.3f, -25.4f);
    glVertex3f(-16.0f, 6.9f, -25.4f);
    glVertex3f(-14.8f, 8.0f, -25.4f);

    glVertex3f(16.8f, 4.5f, -25.4f);
    glVertex3f(16.8f, 8.5f, -25.4f);
    glVertex3f(16.8f, 7.1f, -25.4f);
    glVertex3f(15.6f, 8.1f, -25.4f);
    glVertex3f(16.8f, 6.7f, -25.4f);
    glVertex3f(18.1f, 7.8f, -25.4f);
    glEnd();

    glDepthMask(GL_TRUE);
    glEnable(GL_LIGHTING);
}

void drawSearchlightBeams() {
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (int side = 0; side < 2; side++) {
        float dir = side == 0 ? -1.0f : 1.0f;
        float x = dir * 8.8f;

        glColor4f(0.55f, 0.85f, 1.0f, 0.16f);
        glBegin(GL_TRIANGLES);
        glVertex3f(x, wallTop + 0.2f, -4.6f);
        glVertex3f(x + dir * 5.5f, 16.0f, -24.5f);
        glVertex3f(x + dir * 1.8f, 16.0f, -24.5f);
        glEnd();

        glColor3f(0.78f, 0.92f, 1.0f);
        glPushMatrix();
        glTranslatef(x, wallTop + 0.1f, -4.6f);
        glScalef(0.22f, 0.22f, 0.22f);
        glutSolidSphere(1.0, 12, 12);
        glPopMatrix();
    }

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawSupplyCrates() {
    for (int i = 0; i < 4; i++) {
        float x = -7.0f + i * 4.6f;
        float z = -3.6f - (i % 2) * 1.2f;

        glColor3f(0.24f, 0.28f, 0.18f);
        glPushMatrix();
        glTranslatef(x, wallBottom + 0.45f, z);
        glScalef(0.9f, 0.8f, 0.9f);
        glutSolidCube(1.0f);
        glPopMatrix();

        glColor3f(0.75f, 0.82f, 0.24f);
        glBegin(GL_QUADS);
        glVertex3f(x - 0.35f, wallBottom + 0.55f, z + 0.46f);
        glVertex3f(x + 0.35f, wallBottom + 0.55f, z + 0.46f);
        glVertex3f(x + 0.35f, wallBottom + 0.88f, z + 0.46f);
        glVertex3f(x - 0.35f, wallBottom + 0.88f, z + 0.46f);
        glEnd();
    }
}

void drawFloorGuides() {
    glDisable(GL_LIGHTING);
    glLineWidth(3.0f);
    glColor3f(0.85f, 0.80f, 0.35f);
    glBegin(GL_LINES);
    for (float x = -8.0f; x <= 8.0f; x += 4.0f) {
        glVertex3f(x, wallBottom + 0.03f, 4.0f);
        glVertex3f(x, wallBottom + 0.03f, -8.6f);
    }
    glEnd();

    glColor4f(0.25f, 0.65f, 0.72f, 0.20f);
    glBegin(GL_QUADS);
    glVertex3f(-9.5f, wallBottom + 0.02f, -1.0f);
    glVertex3f(9.5f, wallBottom + 0.02f, -1.0f);
    glVertex3f(9.5f, wallBottom + 0.02f, -2.4f);
    glVertex3f(-9.5f, wallBottom + 0.02f, -2.4f);
    glEnd();
    glEnable(GL_LIGHTING);
}

void drawSideBarricades() {
    glColor3f(0.22f, 0.20f, 0.18f);
    for (int side = 0; side < 2; side++) {
        float dir = side == 0 ? -1.0f : 1.0f;
        float x = dir * 9.4f;

        glPushMatrix();
        glTranslatef(x, wallBottom + 1.5f, -5.5f);
        glScalef(0.5f, 3.8f, 0.5f);
        glutSolidCube(1.0f);
        glPopMatrix();

        for (int i = 0; i < 5; i++) {
            glPushMatrix();
            glTranslatef(x - dir * 0.35f, wallBottom + 0.8f + i * 0.9f, -4.6f - i * 0.7f);
            glRotatef(18.0f * dir, 0, 1, 0);
            glScalef(0.15f, 0.15f, 1.8f);
            glutSolidCube(1.0f);
            glPopMatrix();
        }
    }
}

void drawWarningLamps() {
    glDisable(GL_LIGHTING);

    for (int i = 0; i < 3; i++) {
        float x = -6.0f + i * 6.0f;

        glColor3f(0.08f, 0.08f, 0.08f);
        glBegin(GL_LINES);
        glVertex3f(x, wallTop + 0.8f, -4.0f);
        glVertex3f(x, wallTop - 0.3f, -4.0f);
        glEnd();

        glColor3f(0.95f, 0.20f + 0.08f * i, 0.10f);
        glPushMatrix();
        glTranslatef(x, wallTop - 0.45f, -4.0f);
        glScalef(0.35f, 0.35f, 0.35f);
        glutSolidSphere(1.0, 14, 14);
        glPopMatrix();

        glColor4f(0.70f, 0.08f, 0.06f, 0.18f);
        glBegin(GL_TRIANGLES);
        glVertex3f(x, wallTop - 0.55f, -4.0f);
        glVertex3f(x - 0.75f, wallTop - 1.8f, -4.6f);
        glVertex3f(x + 0.75f, wallTop - 1.8f, -4.6f);
        glEnd();
    }

    glEnable(GL_LIGHTING);
}

void drawToxicPools() {
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (int i = 0; i < 3; i++) {
        float x = -5.5f + i * 5.2f;
        float z = -7.0f + (i % 2) * 1.1f;
        glColor4f(0.10f, 0.72f, 0.18f, 0.36f);
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(x, wallBottom + 0.02f, z);
        for (int j = 0; j <= 36; j++) {
            float angle = 2.0f * 3.1416f * j / 36;
            glVertex3f(x + cos(angle) * 0.95f, wallBottom + 0.02f, z + sin(angle) * 0.55f);
        }
        glEnd();

        glColor4f(0.55f, 1.0f, 0.65f, 0.12f);
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(x, wallBottom + 0.03f, z);
        for (int j = 0; j <= 36; j++) {
            float angle = 2.0f * 3.1416f * j / 36;
            glVertex3f(x + cos(angle) * 0.55f, wallBottom + 0.03f, z + sin(angle) * 0.26f);
        }
        glEnd();
    }

    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawSpikes() {
    glColor3f(0.18f, 0.18f, 0.19f);
    for (int i = 0; i < 8; i++) {
        float x = -7.0f + i * 2.0f;
        glPushMatrix();
        glTranslatef(x, wallBottom + 0.35f, -8.8f);
        glRotatef(-90, 1, 0, 0);
        glutSolidCone(0.22f, 0.9f, 8, 8);
        glPopMatrix();
    }
}
// ---------------- ROOM ----------------
void drawRoom() {

    glPushMatrix();
    initWallDetails();

    // Make sure lighting works properly
    glEnable(GL_LIGHTING);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    // ======================
    // HORROR SKY
    // ======================
    drawHorrorSky();
    drawSearchlightBeams();

    // ======================
    // FLOOR
    // ======================
    float groundDx, groundDy, groundDz;
    getGunDirection(groundDx, groundDy, groundDz);

    float groundCenterX = SHOOTER_X + groundDx * 6.0f;
    float groundNearZ = SHOOTER_Z + 14.0f;
    float groundFarZ = wallZ - 24.0f;
    float groundLeftEdge = groundCenterX - 28.0f;
    float groundRightEdge = groundCenterX + 28.0f;
    float tileSize = 2.0f;

    glNormal3f(0, 1, 0);
    for (float x = groundLeftEdge; x < groundRightEdge; x += tileSize) {
        for (float z = groundFarZ; z < groundNearZ; z += tileSize) {
            int tileIndex = static_cast<int>((x - groundLeftEdge) / tileSize) +
                            static_cast<int>((z - groundFarZ) / tileSize);

            if (tileIndex % 2 == 0)
                glColor3f(0.35f, 0.28f, 0.22f);
            else
                glColor3f(0.30f, 0.25f, 0.20f);

            glBegin(GL_QUADS);
            glVertex3f(x, wallBottom, z + tileSize);
            glVertex3f(x + tileSize, wallBottom, z + tileSize);
            glVertex3f(x + tileSize, wallBottom, z);
            glVertex3f(x, wallBottom, z);
            glEnd();
        }
    }

    // ======================
    // BACK WALL (shooting range style)
    // ======================
    drawShootingWall();


    // ======================
    // BULLET HOLES (fake)
    // ======================
    glColor3f(0.05f, 0.05f, 0.05f);

    for (int i = 0; i < 20; i++) {
        glPushMatrix();
        glTranslatef(holes[i].x, holes[i].y, wallZ + 0.01f);
        glutSolidSphere(0.05, 6, 6);
        glPopMatrix();
    }

    // ======================
    // OBJECTS
    // ======================
    drawSandbag(-5, wallBottom + 0.2f, -5);
    drawSandbag(3,  wallBottom + 0.2f, -6);

    drawAmmoBox(-2, wallBottom + 0.3f, -4);
    drawAmmoBox(4,  wallBottom + 0.3f, -7);

    drawFire(0,  wallBottom + 0.3f, -6);
    drawSmoke(0, wallBottom + 0.5f, -6);
    drawFloorGuides();
    drawSideBarricades();
    drawWarningLamps();
    drawToxicPools();
    drawSpikes();
    drawSupplyCrates();
    drawGroundComponents();
    drawSideScenery(groundLeftEdge, groundRightEdge);

    glColor3f(0.25f, 0.25f, 0.28f);
    glPushMatrix();
    glTranslatef(SHOOTER_X, wallBottom + 0.25f, SHOOTER_Z);
    glScalef(1.8f, 0.35f, 1.8f);
    glutSolidCube(1.0f);
    glPopMatrix();

    glPopMatrix();
}
// ---------------- CROSSHAIR ----------------
void drawCrosshair() {
    glLineWidth(2.0f);
    glColor3f(0.0f, 1.0f, 0.2f);

    int x = width / 2;
    int y = height / 2;

    glBegin(GL_LINES);
    glVertex2f(x - 18, y);
    glVertex2f(x - 6, y);

    glVertex2f(x + 6, y);
    glVertex2f(x + 18, y);

    glVertex2f(x, y - 18);
    glVertex2f(x, y - 6);

    glVertex2f(x, y + 6);
    glVertex2f(x, y + 18);
    glEnd();

    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 40; i++) {
        float a = 2.0f * 3.1416f * i / 40;
        glVertex2f(x + cos(a) * 5, y + sin(a) * 5);
    }
    glEnd();
}

// ---------------- DISPLAY ----------------
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 3D scene
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(100, (float)width / height, 0.1, 100);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    float dx, dy, dz;
    getGunDirection(dx, dy, dz);
    gluLookAt(SHOOTER_X, 2.9f, SHOOTER_Z + 4.2f,
              SHOOTER_X + dx * 5.0f, 1.95f + dy * 2.8f, SHOOTER_Z + dz * 8.5f,
              0, 1, 0);

    setupLight();

    drawRoom();
    drawShooter();
    drawGun();
    drawBullets();
    drawMedicines();

    for (size_t i = 0; i < zombies.size(); i++) {
        drawRobotShadow(zombies[i].x, zombies[i].z, zombies[i].scale);
        drawZombie3D(zombies[i]);
    }

    // 2D UI
    glDisable(GL_LIGHTING);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, width, 0, height);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Top UI bar
    glColor3f(0.1f, 0.2f, 0.5f);
    glBegin(GL_QUADS);
    glVertex2f(0, height - 50);
    glVertex2f(width, height - 50);
    glVertex2f(width, height);
    glVertex2f(0, height);
    glEnd();

    glColor3f(1, 1, 1);

    char s[80];

    snprintf(s, sizeof(s), "Score: %d", score);
    drawText(20, height - 30, s);

    snprintf(s, sizeof(s), "Zombies: %lu", (unsigned long)zombies.size());
    drawText(width - 170, height - 30, s);

    snprintf(s, sizeof(s), "Lives: %d", shooterChances);
    drawText(width - 170, height - 70, s);

    drawText(20, height - 70, "Shoot medicine to earn lives");

    float lifeRatio = shooterLife / SHOOTER_MAX_LIFE;
    if (lifeRatio < 0.0f)
        lifeRatio = 0.0f;

    glColor3f(0.18f, 0.18f, 0.20f);
    glBegin(GL_QUADS);
    glVertex2f(width / 2 - 140, height - 38);
    glVertex2f(width / 2 + 20, height - 38);
    glVertex2f(width / 2 + 20, height - 18);
    glVertex2f(width / 2 - 140, height - 18);
    glEnd();

    if (lifeRatio > 0.6f)
        glColor3f(0.18f, 0.82f, 0.28f);
    else if (lifeRatio > 0.3f)
        glColor3f(0.95f, 0.72f, 0.16f);
    else
        glColor3f(0.88f, 0.14f, 0.12f);

    glBegin(GL_QUADS);
    glVertex2f(width / 2 - 138, height - 36);
    glVertex2f(width / 2 - 138 + 156.0f * lifeRatio, height - 36);
    glVertex2f(width / 2 - 138 + 156.0f * lifeRatio, height - 20);
    glVertex2f(width / 2 - 138, height - 20);
    glEnd();

    glColor3f(1, 1, 1);
    snprintf(s, sizeof(s), "Life: %.0f%%", shooterLife);
    drawText(width / 2 + 35, height - 30, s);

    snprintf(s, sizeof(s), "Aim Yaw: %.0f  Pitch: %.0f", shooterGun.yaw, shooterGun.pitch);
    drawText(width / 2 - 115, height - 70, s);

    if (gameOver) {
        if (failed) {
            drawText(width / 2 - 170, height / 2, "ALL 3 LIFE CHANCES ARE USED!");
            drawText(width / 2 - 170, height / 2 - 40, "Press R to Restart");
        } else {
            drawText(width / 2 - 90, height / 2, "YOU SURVIVED!");
            drawText(width / 2 - 170, height / 2 - 40, "Press R to Restart");
        }
    }

    if (!gameOver) {
        drawCrosshair();
    }

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glutSwapBuffers();
}

// ---------------- MOUSE ----------------
void mouse(int button, int state, int x, int y) {
    mouseScreenX = x;
    mouseScreenY = height - y;
}

void mouseMove(int x, int y) {
    mouseScreenX = x;
    mouseScreenY = height - y;
    glutPostRedisplay();
}

// ---------------- KEYBOARD ----------------
void keyboard(unsigned char key, int x, int y) {
    if ((key == 's' || key == 'S') && !gameOver)
        fireBullet();

    if ((key == 'r' || key == 'R') && gameOver) {
        resetGame();
    }

    if (key == 27) {
        shutdownAudio();
        exit(0);
    }
}

void specialKeyboard(int key, int x, int y) {
    if (key == GLUT_KEY_LEFT)
        aimLeft = true;
    else if (key == GLUT_KEY_RIGHT)
        aimRight = true;
    else if (key == GLUT_KEY_UP)
        aimUp = true;
    else if (key == GLUT_KEY_DOWN)
        aimDown = true;
}

void specialKeyboardUp(int key, int x, int y) {
    if (key == GLUT_KEY_LEFT)
        aimLeft = false;
    else if (key == GLUT_KEY_RIGHT)
        aimRight = false;
    else if (key == GLUT_KEY_UP)
        aimUp = false;
    else if (key == GLUT_KEY_DOWN)
        aimDown = false;
}

// ---------------- RESHAPE ----------------
void reshape(int w, int h) {
    width = w;
    height = h;

    if (height == 0)
        height = 1;

    glViewport(0, 0, width, height);
}

// ---------------- ANIMATION TIMER ----------------
void animationTimer(int v) {
    int nowMs = glutGet(GLUT_ELAPSED_TIME);
    if (nowMs - lastLightChangeTimeMs >= LIGHT_CYCLE_MS) {
        currentLightMode = (currentLightMode + 1) % 4;
        lastLightChangeTimeMs = nowMs;
    }

    if (!gameOver) {
        updateGunAim();
        updateBullets();
        updateMedicines();
        updateZombies();

        if (shootCooldown > 0)
            shootCooldown--;
        if (muzzleFlashFrames > 0)
            muzzleFlashFrames--;

        zombieSpawnTimer++;
        if (zombieSpawnTimer >= ZOMBIE_SPAWN_FRAMES) {
            spawnZombie();
            zombieSpawnTimer = 0;
        }
    }

    glutPostRedisplay();
    glutTimerFunc(16, animationTimer, 0);
}
 
// ---------------- INIT ----------------
void init() {
    resetGame();
    initAudio();
    setupLight();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glShadeModel(GL_SMOOTH);
    glClearColor(0.30f, 0.38f, 0.50f, 1.0f);

    for (int i = 0; i < 3; i++)
        spawnZombie();
}

// ---------------- MAIN ----------------
int main(int argc, char** argv) {
    srand(time(0));
    atexit(shutdownAudio);

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(width, height);

    int screenWidth = glutGet(GLUT_SCREEN_WIDTH);
    int screenHeight = glutGet(GLUT_SCREEN_HEIGHT);

    glutInitWindowPosition((screenWidth - width) / 2,
                           (screenHeight - height) / 2);

    glutCreateWindow("Zoombie Shooter");

    init();

    glutDisplayFunc(display);
    glutMouseFunc(mouse);
    glutPassiveMotionFunc(mouseMove);
    glutMotionFunc(mouseMove);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeyboard);
    glutSpecialUpFunc(specialKeyboardUp);
    glutReshapeFunc(reshape);

    glutTimerFunc(16, animationTimer, 0);

    glutSetCursor(GLUT_CURSOR_NONE);

    glutMainLoop();

    return 0;
}
