#include <Bluepad32.h>

int rightMotorPin = 12;
int leftMotorPin = 14;

int resolutionBits = 14; 
int frequency = 50; 
int maxDuty = (1 << resolutionBits) - 1; 

// int backwardsMin = (0.8/ 20.0) * maxDuty; 
// int backwardsMax = (1.1/20.0) * maxDuty; 
// int neutral = (1.5  / 20.0) * maxDuty;   // arm/neutral
// int forwardMin = (1.92 / 20.0) * maxDuty;   // forward start
// int forwardMax = (2.2  / 20.0) * maxDuty;
int backwardsMin = 350; 
int backwardsMax = 1050; 
int neutral = 1223; 
int forwardMin = 1300; 
int forwardMax = 2100;

const int rightMotorChannel = 4; 
const int leftMotorChannel = 5;

int currentLeftDuty = neutral; 
int currentRightDuty = neutral;

float rampStep = 2.5f; 

float currentLeftPercent = 0.0f; 
float currentRightPercent = 0.0f;

ControllerPtr myGamePad = nullptr;  

// ****Bluetooth Logic****
void initalizeBluepad32() {
   BP32.setup(&onConnectedController, &onDisconnectedController);
   //BP32.forgetBluetoothKeys(); 
   BP32.enableVirtualDevice(false);
}

void onConnectedController(ControllerPtr controller) {
  Serial.println("Controller Connected"); 
  myGamePad = controller;
}

void onDisconnectedController(ControllerPtr controller) {
  Serial.println("Controller Disconnected"); 
  if (myGamePad == controller) {
    myGamePad = nullptr;
    // Add emergency brake here
  }
}

void bluepad32Loop() {
  bool dataUpdated = BP32.update(); 
  if (dataUpdated) {
    updateDrive();
    
    vTaskDelay(1); 
  }
  delay(150); 
}

// ****Motor controlling logic****
void intializeMotors() {
  ledcSetup(rightMotorChannel, frequency, resolutionBits); 
  ledcAttachPin(rightMotorPin, rightMotorChannel); 

  ledcSetup(leftMotorChannel, frequency, resolutionBits);   
  ledcAttachPin(leftMotorPin, leftMotorChannel); 

  // ARM THE ESC
  ledcWrite(rightMotorChannel, neutral);
  ledcWrite(leftMotorChannel, neutral);
  delay(2000); // 2 seconds to arm
}

int getMotorSpeed(float speedPercent, int direction) {
  if (direction == 0) {
    return int(speedPercent * 0.01f * (backwardsMax - backwardsMin) + backwardsMin);
  }
  else if (direction == 1) {
    return int(speedPercent * 0.01f * (forwardMax - forwardMin) + forwardMin);
  }
  else {
    return neutral;
  }
}

int percentToDuty(float percent) {
  if (percent > 0) {
    return getMotorSpeed(percent, 1);
  } 
  else if (percent < 0) {
    return getMotorSpeed(-percent, 0);
  }
  return neutral;
}

void writeMotor(int motorChannel, float percent) {
  int duty = percentToDuty(percent);
  if motorChannel == rightMotorChannel {
    percent = -percent;
  }
  ledcWrite(motorChannel, duty);
}

// Use ramping instead of these, these are still implemented if you would wanna test 
void motorForward(int motorChannel, float speedPercent) {
  ledcWrite(motorChannel, getMotorSpeed(speedPercent, 1)); 
}

void motorBackward(int motorChannel, float speedPercent) {
  ledcWrite(motorChannel, getMotorSpeed(speedPercent, 0)); 
}

void motorNeutral(int motorChannel) {
  ledcWrite(motorChannel, getMotorSpeed(0,3)); 
}

// void moveForward(float speedPercent) {
//   moveForward(leftMotorChannel, speedPercent); 
//   moveForward(rightMotorChannel, speedPercent); 
// }

// void moveBackward(float speedPercent) {
//   moveBackward(leftMotorChannel, speedPercent); 
//   moveBackward(rightMotorChannel, speedPercent); 
// }

void emergencyBreak() {
    motorNeutral(leftMotorChannel); 
    motorNeutral(rightMotorChannel);
}

float getThrottlePercent() {
  if (!myGamePad) {
    return 0.0f;
  }

  return float(myGamePad->throttle()) / 1023.0f * 100.0f;
}

float getBrakePercent() {
  if (!myGamePad) {
    return 0.0f;
  }

  return float(myGamePad->brake()) / 1023.0f * 100.0f;
}

float getTurnPercent() {
  if (!myGamePad) {
    return 0.0f; 
  }
  return float(myGamePad->axisX()) / 512.0f * 100.0f; 
}

float rampToward(float current, float target) {
  if (current < target) {
    current = current + rampStep; 
    if (current > target) {
      current = target;
    }
  }
  else if (current > target) {
    current = current - rampStep;
    if (current < target) {
      current = target;
    }
  }
  return current;
}

// Main logic for moving the motors 
void applyTurning(float basePercent, float turnPercent) {
  turnPercent = turnPercent * 0.5f; 
  float leftTarget = basePercent; 
  float rightTarget = basePercent; 

  if (turnPercent > 5) {
    leftTarget = leftTarget - abs(turnPercent); 
  }
  else if (turnPercent < -5) {
    rightTarget = rightTarget - abs(turnPercent);
  }

  if (leftTarget < -100) leftTarget = -100;
  if (leftTarget > 100)  leftTarget = 100;
  if (rightTarget < -100) rightTarget = -100;
  if (rightTarget > 100)  rightTarget = 100;

  currentLeftPercent = rampToward(currentLeftPercent, leftTarget); 
  currentRightPercent = rampToward(currentRightPercent, rightTarget);

  writeMotor(leftMotorChannel, currentLeftPercent);
  writeMotor(rightMotorChannel, currentRightPercent);
}

void updateDrive() {
  if (!myGamePad) {
    // Should replace with emergency break
    applyTurning(0,0); 
    return; 

    bool mvBrake = (myGamePad->buttons() & (1<<1)); // Emergency break boolean, only true if O is pressed

    if (mvBrake == true) { // Make sure braking supercedes all else
      emergencyBreak();
    }
  }

  // Get how much to turn from the joystick
  float throttle = getThrottlePercent();
  float brake = getBrakePercent(); 
  float turn = getTurnPercent();

  float base = throttle - brake; 
  base = constrain(base, -100, 100); 

  applyTurning(base, turn); 
  }


void setup() {
  Serial.begin(115200);
  initalizeBluepad32(); 
  intializeMotors(); 
 
}


void loop() {
  bluepad32Loop(); 
  
}
