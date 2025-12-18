#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include<conio.h>
#include <time.h>
#include <unistd.h>


// Color codes for terminal output (ANSI escape codes)
#define RESET_COLOR "\x1b[0m"
#define GREEN_COLOR "\x1b[32m"
#define RED_COLOR "\x1b[31m"
#define YELLOW_COLOR "\x1b[33m"
#define BLUE_COLOR "\x1b[34m"
#define BLINK_COLOR "\x1b[5m" // Blinking text
#define MAGENTA_COLOR "\033[35m"
#define CYAN_COLOR "\033[36m"
#define MAX_FLIGHTS 50        
#define MAX_RUNWAYS 3         
#define EVENT_BUFFER_SIZE 100 
#define MAX_ACTION_LENGTH 200 
#define MAX_CREW 30
#define FILENAME "crew_data.txt"
// User structure
struct User {
  char username[20];
  char password[20];
  char role[20];
};

// Crew structure
typedef struct {
  int crew_id;
  char name[50];
  char role[20];
  int assigned_flight; // <-- flight number is an INT
  int duty_hours;
} Crew;

// Passenger structure
struct Passenger {
  char flight_id[10];
  char name[50];
  char seat[5];
  char special_requests[100];
};

// Flight structure (unified from all modules)
struct Flight {
  int id;
  char airline[50];
  char departure[50];
  char destination[50];
  char departureTime[10];
  char arrivalTime[10];
  char status[20];
  int runway;
  int delay_minutes;
};

// Runway structure
struct Runway {
  int runway_id;
  char status[20];
};

// Emergency event structure
typedef struct {
  int event_id;
  int flight_id;
  time_t timestamp;
  int emergency_type; // 1=mechanical, 2=medical, 3=weather, 4=security
  int severity;       // 1-5 scale
  char action[MAX_ACTION_LENGTH]; // Admin-provided action message
} EmergencyEvent;

// Rescheduling Log structure
struct RescheduleLog {
  int normal_flight_id;
  int emergency_flight_id;
  int original_runway_id;
  int new_runway_id;
  int delay_minutes;
};

// Circular buffer for real-time events
typedef struct {
  EmergencyEvent events[EVENT_BUFFER_SIZE];
  int head;
  int tail;
  sem_t mutex;
} EventBuffer;

// Global variables
struct Flight flights[MAX_FLIGHTS];
int flightCount = 0;
struct Runway runways[MAX_RUNWAYS];
EventBuffer eventBuffer;
EmergencyEvent emergency_logs[MAX_FLIGHTS];
int emergency_log_count = 0;
struct RescheduleLog reschedule_logs[MAX_FLIGHTS];
int reschedule_log_count = 0;
char currentUserRole[20] = "";

// Function declarations
EmergencyEvent get_user_input();
void display_emergency_reports();

void clearInputBuffer();
int timeToMinutes(const char *time);
void minutesToTime(int minutes, char *buffer);
void sortFlightsByDepartureTime();
void loadFlights();
void saveFlights();
bool isRunwayAvailableAtTime(int runway, int time);
bool isRunwayAvailable(int runway, const char *depTime);
int findAvailableRunway(const char *depTime, char *suggestedTime);
void allocateRunwaysWithTimeAdjustment();
void emergencyLanding();
void addFlight();
void updateFlight();
void deleteFlight();
void displayFlights();
void getPassword(char *password);
void hashpassword(char password[], char hashedpassword[]);
void originalpassword(char hashedpassword[], char originalpassword[]);
void saveusertofile(struct User user);
void lockuser(char *username);
int isuserlocked(char *username);
int isusernameexists(char *username);

void savePassengerToFile(struct Passenger passenger);
void displayCrew(Crew crew);
int loadCrewData(Crew crew[]);
void saveCrewData(Crew crew[], int size);
void addCrewMember(Crew crew[], int *size);
void editCrewMember(Crew crew[], int size);
void removeCrewMember(Crew crew[], int *size);
void searchCrewMember(Crew crew[], int size);
void displayAllCrew(Crew crew[], int size);
void addPassenger();
void viewPassengers();
void registeruser();
int loginuser(char *loggedinrole);
void viewlockedusers();
void unlockuser();
void updatepassword();
void deleteuser();
void adduser();
void displayFlightSchedule();
void generateFlightReport();
void generateDelayReport();
void flightSummary();
void generateRunwayReport();
void initializeRunways();
void init_event_buffer(EventBuffer *buffer);
EmergencyEvent get_user_input();
void handle_emergency(EmergencyEvent event);
void *event_detection_thread(void *arg);
void *event_processing_thread(void *arg);
int is_valid_flight_id(int flight_id);
void display_emergency_reports();
void displayRunwayAllocation();
void analyzeDelays();
void assignCrewToFlight(Crew crew[], int *crewSize);
void viewCrewAssignments(Crew crew[], int crewSize);

// Utility functions
void clearInputBuffer() {
  int c;
  while ((c = getchar()) != '\n' && c != EOF)
    ;
}

int timeToMinutes(const char *time) {
  int h, m;
  if (sscanf(time, "%d:%d", &h, &m) != 2)
    return -1;
  return h * 60 + m;
}

void minutesToTime(int minutes, char *buffer) {
  sprintf(buffer, "%02d:%02d", minutes / 60, minutes % 60);
}

void sortFlightsByDepartureTime() {
  for (int i = 0; i < flightCount - 1; i++) {
    for (int j = i + 1; j < flightCount; j++) {
      if (timeToMinutes(flights[i].departureTime) >
          timeToMinutes(flights[j].departureTime)) {
        struct Flight temp = flights[i];
        flights[i] = flights[j];
        flights[j] = temp;
      }
    }
  }
}

// File operations
void loadFlights() {
  FILE *file = fopen("./flight_schedule.csv", "r");
  if (!file) {
    // Try to use the provided file
    file = fopen("flight_schedule-2.csv", "r");
    if (!file) {
      file = fopen("flight_schedule.csv", "w");
      if (file) {
        fprintf(file, "ID,Airline,Departure,Destination,Departure Time,Arrival "
                      "Time,Status,Runway\n");
        fclose(file);
        printf("Created new flight schedule file.\n");
      }
      return;
    }

    // Copy the content to flight_schedule.csv for future use
    FILE *newFile = fopen("flight_schedule.csv", "w");
    if (newFile) {
      char buffer[1024];
      size_t n;
      while ((n = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        fwrite(buffer, 1, n, newFile);
      }
      fclose(newFile);
      fseek(file, 0, SEEK_SET); // Reset file pointer to the beginning
    }
  }

  char line[256];
  fgets(line, sizeof(line), file); // Skip header

  while (fgets(line, sizeof(line), file) && flightCount < MAX_FLIGHTS) {
    line[strcspn(line, "\n")] = '\0';

    struct Flight f = {0};
    char *tokens[8];
    char *token = strtok(line, ",");

    for (int i = 0; token && i < 8; i++) {
      tokens[i] = token;
      token = strtok(NULL, ",");
    }

    if (tokens[0])
      f.id = atoi(tokens[0]);
    if (tokens[1])
      strncpy(f.airline, tokens[1], sizeof(f.airline) - 1);
    if (tokens[2])
      strncpy(f.departure, tokens[2], sizeof(f.departure) - 1);
    if (tokens[3])
      strncpy(f.destination, tokens[3], sizeof(f.destination) - 1);
    if (tokens[4])
      strncpy(f.departureTime, tokens[4], sizeof(f.departureTime) - 1);
    if (tokens[5])
      strncpy(f.arrivalTime, tokens[5], sizeof(f.arrivalTime) - 1);
    if (tokens[6])
      strncpy(f.status, tokens[6], sizeof(f.status) - 1);
    if (tokens[7])
      f.runway = atoi(tokens[7]);
    f.delay_minutes = 0; // Initialize delay minutes

    flights[flightCount++] = f;
  }
  fclose(file);
  printf(GREEN_COLOR "Loaded %d flights from flight schedule.\n" RESET_COLOR,
         flightCount);
}

void saveFlights() {
  FILE *file = fopen("flight_schedule.csv", "w");
  if (!file) {
    printf("Error saving flight data!\n");
    return;
  }

  fprintf(file, "ID,Airline,Departure,Destination,Departure Time,Arrival "
                "Time,Status,Runway\n");
  for (int i = 0; i < flightCount; i++) {
    fprintf(file, "%d,%s,%s,%s,%s,%s,%s,%d\n", flights[i].id,
            flights[i].airline, flights[i].departure, flights[i].destination,
            flights[i].departureTime, flights[i].arrivalTime, flights[i].status,
            flights[i].runway);
  }
  fclose(file);
}

// Runway Management Functions
bool isRunwayAvailableAtTime(int runway, int time) {
  for (int i = 0; i < flightCount; i++) {
    if (flights[i].runway == runway) {
      int flightTime = timeToMinutes(flights[i].departureTime);
      if (flightTime != -1 && abs(flightTime - time) < 15) {
        return false; // Runway is already occupied
      }
    }
  }
  return true; // Runway is available
}

bool isRunwayAvailable(int runway, const char *depTime) {
  int time = timeToMinutes(depTime);
  return isRunwayAvailableAtTime(runway, time);
}

int findAvailableRunway(const char *depTime, char *suggestedTime) {
  int newTime = timeToMinutes(depTime);
  if (newTime == -1)
    return 0;

  int runway1Free, runway2Free;
  int nextAvailableTime = newTime;

  while (1) {
    runway1Free = 1;
    runway2Free = 1;

    for (int i = 0; i < flightCount; i++) {
      if (strcmp(flights[i].status, "Emergency") == 0)
        continue;
      int flightTime = timeToMinutes(flights[i].departureTime);
      if (flightTime == -1)
        continue;

      if (abs(nextAvailableTime - flightTime) < 15) {
        if (flights[i].runway == 1)
          runway1Free = 0;
        else if (flights[i].runway == 2)
          runway2Free = 0;
      }
    }

    if (runway1Free || runway2Free) {
      minutesToTime(nextAvailableTime, suggestedTime);
      return runway1Free ? 1 : 2;
    }
    nextAvailableTime += 5;
  }
}

void allocateRunwaysWithTimeAdjustment() {
  bool changesMade = false;
  sortFlightsByDepartureTime();

  // First pass: Handle emergency flights (priority)
  for (int i = 0; i < flightCount; i++) {
    if (strcmp(flights[i].status, "Emergency") == 0) {
      int currentTime = timeToMinutes(flights[i].departureTime);
      if (currentTime == -1)
        continue;

      // Try to assign to runway 3 first
      if (isRunwayAvailableAtTime(3, currentTime)) {
        if (flights[i].runway != 3) { // Only print if changed
          printf(RED_COLOR
                 "Emergency Flight %d assigned to Runway 3 at %s\n" RESET_COLOR,
                 flights[i].id, flights[i].departureTime);
          flights[i].runway = 3;
          changesMade = true;
        }
        continue;
      }

      // If runway 3 not available, find earliest available slot
      int bestTime = currentTime;
      int bestRunway = 0;
      char newTime[10];

      for (int runway = 1; runway <= 3; runway++) {
        int tryTime = currentTime;
        while (tryTime <= currentTime + 120) { // Check 2 hours ahead
          if (isRunwayAvailableAtTime(runway, tryTime)) {
            if (bestRunway == 0 || tryTime < bestTime) {
              bestRunway = runway;
              bestTime = tryTime;
            }
            break;
          }
          tryTime += 5;
        }
      }

      if (bestRunway != 0 &&
          bestRunway != flights[i].runway) { // Print only if changed
        minutesToTime(bestTime, newTime);
        printf(RED_COLOR "Emergency Flight %d moved to Runway %d at %s (15-min "
                         "separation required)\n" RESET_COLOR,
               flights[i].id, bestRunway, newTime);
        flights[i].runway = bestRunway;
        strcpy(flights[i].departureTime, newTime);
        changesMade = true;
      }
    }
  }

  // Second pass: Handle regular flights
  for (int i = 0; i < flightCount; i++) {
    if (strcmp(flights[i].status, "Emergency") != 0) {
      int currentTime = timeToMinutes(flights[i].departureTime);
      if (currentTime == -1)
        continue;

      int prevRunway = flights[i].runway; // Store previous runway

      if (!isRunwayAvailable(prevRunway, flights[i].departureTime)) {
        int bestTime = currentTime;
        int bestRunway = 0;
        char newTime[10];

        for (int runway = 1; runway <= 3; runway++) {
          int tryTime = currentTime;
          while (tryTime <= currentTime + 60) { // Check 1 hour ahead
            if (isRunwayAvailableAtTime(runway, tryTime)) {
              if (bestRunway == 0 || tryTime < bestTime) {
                bestRunway = runway;
                bestTime = tryTime;
              }
              break;
            }
            tryTime += 5;
          }
        }

        if (bestRunway != 0 &&
            bestRunway != prevRunway) { // Only print if runway changed
          minutesToTime(bestTime, newTime);
          printf(BLUE_COLOR "Adjusted Flight %d from Runway %d to Runway %d at "
                            "%s\n" RESET_COLOR,
                 flights[i].id, prevRunway, bestRunway, newTime);
          flights[i].runway = bestRunway;
          strcpy(flights[i].departureTime, newTime);
          flights[i].delay_minutes = bestTime - currentTime;
          if (strcmp(flights[i].status, "On Time") == 0) {
            strcpy(flights[i].status, "Adjusted");
          }
          changesMade = true;
        }
      }
    }
  }

  if (changesMade) {
    saveFlights();
    printf("Runways reallocated with 15-minute separation enforced!\n");
  } else {
    printf("No changes needed - all flights comply with separation rules.\n");
  }
}

void emergencyLanding() {
  int id;
  printf("Enter Flight ID for emergency: ");
  if (scanf("%d", &id) != 1) {
    printf("Invalid input!\n");
    clearInputBuffer();
    return;
  }
  clearInputBuffer();

  // Find the flight
  int flightIndex = -1;
  for (int i = 0; i < flightCount; i++) {
    if (flights[i].id == id) {
      flightIndex = i;
      break;
    }
  }

  // If new emergency flight
  if (flightIndex == -1) {
    flightIndex = flightCount++;
    flights[flightIndex].id = id;
    printf("Enter Departure Time (HH:MM) for emergency: ");
    scanf("%9s", flights[flightIndex].departureTime);
    clearInputBuffer();
    strcpy(flights[flightIndex].status, "Emergency");
  }

  // Check if Runway 3 is already handling an emergency
  bool runway3Occupied = false;
  for (int i = 0; i < flightCount; i++) {
    if (i != flightIndex && flights[i].runway == 3 &&
        strcmp(flights[i].status, "Emergency") == 0) {
      runway3Occupied = true;
      break;
    }
  }

  if (!runway3Occupied) {
    // Assign to Runway 3 if it's free
    flights[flightIndex].runway = 3;
    strcpy(flights[flightIndex].status, "Emergency");
    printf(RED_COLOR "Emergency assigned to Runway 3!\n" RESET_COLOR);
  } else {
    // Runway 3 is busy - alternate between Runway 1 and 2
    static int lastEmergencyRunway =
        1; // Tracks last used runway for alternation

    int currentTime = timeToMinutes(flights[flightIndex].departureTime);
    int nextAvailableTime = currentTime;
    char suggestedTime[10];
    int foundRunway = 0;

    // Try both runways starting with the one not used last
    for (int attempt = 0; attempt < 2 && !foundRunway; attempt++) {
      int tryRunway = (lastEmergencyRunway == 1) ? 2 : 1;

      nextAvailableTime = currentTime;
      while (1) {
        bool runwayFree = true;

        // Check for conflicts with other flights
        for (int j = 0; j < flightCount; j++) {
          if (j == flightIndex)
            continue;
          int flightTime = timeToMinutes(flights[j].departureTime);
          if (flightTime == -1)
            continue;

          if (abs(nextAvailableTime - flightTime) < 15 &&
              flights[j].runway == tryRunway) {
            runwayFree = false;
            break;
          }
        }

        if (runwayFree) {
          foundRunway = tryRunway;
          minutesToTime(nextAvailableTime, suggestedTime);
          lastEmergencyRunway = tryRunway; // Remember which runway we used
          break;
        }
        nextAvailableTime += 5;

        // Prevent infinite loop
        if (nextAvailableTime > (24 * 60))
          break;
      }
    }

    if (foundRunway) {
      flights[flightIndex].runway = foundRunway;
      strcpy(flights[flightIndex].departureTime, suggestedTime);
      strcpy(flights[flightIndex].status, "Emergency");
      printf("Emergency assigned to Runway %d at %s (Runway 3 was occupied)\n",
             foundRunway, suggestedTime);
    } else {
      printf("Could not find available runway for emergency!\n");
      // Remove the flight if it was newly added
      if (flightIndex == flightCount - 1) {
        flightCount--;
      }
      return;
    }
  }

  saveFlights();
}
EmergencyEvent get_user_input() {
  EmergencyEvent new_event;
  char action_input[MAX_ACTION_LENGTH];
  int valid_flight = 0;

  printf("\n=== ENTER EMERGENCY DETAILS ===\n");

  printf("Event ID: ");
  scanf("%d", &new_event.event_id);
  getchar(); // Consume newline

  // Get and validate flight ID
  do {
    printf("Flight ID: ");
    scanf("%d", &new_event.flight_id);
    getchar(); // Consume newline

    valid_flight = is_valid_flight_id(new_event.flight_id);
    if (!valid_flight) {
      printf(RED_COLOR "Invalid Flight ID! This ID does not exist in the "
                       "dataset. Please try again.\n" RESET_COLOR);
    }
  } while (!valid_flight);

  printf(RED_COLOR "Emergency Type (1=Mechanical, 2=Medical, 3=Weather, "
                   "4=Security): " RESET_COLOR);
  scanf("%d", &new_event.emergency_type);
  getchar();

  if (new_event.emergency_type < 1 || new_event.emergency_type > 4) {
    printf(YELLOW_COLOR "Warning: Invalid emergency type. Defaulting to 1 "
                        "(Mechanical).\n" RESET_COLOR);
    new_event.emergency_type = 1;
  }

  printf("Severity (1-5): ");
  scanf("%d", &new_event.severity);
  getchar();

  if (new_event.severity < 1 || new_event.severity > 5) {
    printf(YELLOW_COLOR
           "Warning: Invalid severity. Defaulting to 3.\n" RESET_COLOR);
    new_event.severity = 3;
  }

  printf("Action to be taken: ");
  fgets(action_input, MAX_ACTION_LENGTH, stdin);
  // Remove trailing newline if present
  if (action_input[strlen(action_input) - 1] == '\n') {
    action_input[strlen(action_input) - 1] = '\0';
  }

  strcpy(new_event.action, action_input);
  new_event.timestamp = time(NULL);

  return new_event;
}
// Flight Management Functions
void addFlight() {
  if (flightCount >= MAX_FLIGHTS) {
    printf(
        RED_COLOR
        "Maximum flights reached (%d)! Cannot add more flights.\n" RESET_COLOR,
        MAX_FLIGHTS);
    return;
  }

  struct Flight newFlight = {0};
  newFlight.id = flightCount > 0 ? flights[flightCount - 1].id + 1 : 1;

  printf("\nEnter Flight Details:\n");
  printf("Airline: ");
  scanf("%49s", newFlight.airline);
  printf("Departure City: ");
  scanf("%49s", newFlight.departure);
  printf("Destination City: ");
  scanf("%49s", newFlight.destination);
  printf("Departure Time (HH:MM): ");
  scanf("%9s", newFlight.departureTime);
  printf("Arrival Time (HH:MM): ");
  scanf("%9s", newFlight.arrivalTime);
  strcpy(newFlight.status, "On Time");

  char suggestedTime[10];
  int runway = findAvailableRunway(newFlight.departureTime, suggestedTime);
  if (runway == 0) {
    printf("No available runway at this time! Next available slot at %s. Do "
           "you want to schedule then? (Y/N): ",
           suggestedTime);
    char choice;
    scanf(" %c", &choice);
    if (choice == 'Y' || choice == 'y') {
      strcpy(newFlight.departureTime, suggestedTime);
      runway = findAvailableRunway(newFlight.departureTime, suggestedTime);
    } else {
      printf("Flight not added.\n");
      return;
    }
  }
  newFlight.runway = runway;

  flights[flightCount++] = newFlight;
  saveFlights();
  printf("Flight scheduled at %s on Runway %d\n", newFlight.departureTime,
         runway);
}

void updateFlight() {
  int id;
  printf("Enter Flight ID to update: ");
  if (scanf("%d", &id) != 1) {
    printf("Invalid input!\n");
    clearInputBuffer();
    return;
  }
  clearInputBuffer();

  for (int i = 0; i < flightCount; i++) {
    if (flights[i].id == id) {
      printf("\nCurrent Details:\n");
      printf("1. Airline: %s\n", flights[i].airline);
      printf("2. Departure: %s\n", flights[i].departure);
      printf("3. Destination: %s\n", flights[i].destination);
      printf("4. Departure Time: %s\n", flights[i].departureTime);
      printf("5. Arrival Time: %s\n", flights[i].arrivalTime);
      printf("6. Status: %s\n", flights[i].status);
      printf("7. Runway: %d\n", flights[i].runway);

      printf("\nEnter field number to update (1-7): ");
      int field;
      if (scanf("%d", &field) != 1 || field < 1 || field > 7) {
        printf("Invalid field number!\n");
        clearInputBuffer();
        return;
      }
      clearInputBuffer();

      printf("Enter new value: ");
      char value[50];
      fgets(value, sizeof(value), stdin);
      value[strcspn(value, "\n")] = '\0';

      switch (field) {
      case 1:
        strncpy(flights[i].airline, value, sizeof(flights[i].airline) - 1);
        flights[i].airline[sizeof(flights[i].airline) - 1] = '\0';
        break;
      case 2:
        strncpy(flights[i].departure, value, sizeof(flights[i].departure) - 1);
        flights[i].departure[sizeof(flights[i].departure) - 1] = '\0';
        break;
      case 3:
        strncpy(flights[i].destination, value,
                sizeof(flights[i].destination) - 1);
        flights[i].destination[sizeof(flights[i].destination) - 1] = '\0';
        break;
      case 4:
        strncpy(flights[i].departureTime, value,
                sizeof(flights[i].departureTime) - 1);
        flights[i].departureTime[sizeof(flights[i].departureTime) - 1] = '\0';
        break;
      case 5:
        strncpy(flights[i].arrivalTime, value,
                sizeof(flights[i].arrivalTime) - 1);
        flights[i].arrivalTime[sizeof(flights[i].arrivalTime) - 1] = '\0';
        break;
      case 6:
        strncpy(flights[i].status, value, sizeof(flights[i].status) - 1);
        flights[i].status[sizeof(flights[i].status) - 1] = '\0';
        break;
      case 7:
        flights[i].runway = atoi(value);
        break;
      }

      saveFlights();
      printf("Flight updated!\n");
      return;
    }
  }
  printf("Flight not found!\n");
}

void deleteFlight() {
  int id;
  printf("Enter Flight ID to delete: ");
  if (scanf("%d", &id) != 1) {
    printf("Invalid input!\n");
    clearInputBuffer();
    return;
  }
  clearInputBuffer();

  for (int i = 0; i < flightCount; i++) {
    if (flights[i].id == id) {
      for (int j = i; j < flightCount - 1; j++) {
        flights[j] = flights[j + 1];
      }
      flightCount--;
      saveFlights();
      printf("Flight deleted!\n");
      return;
    }
  }
  printf("Flight not found!\n");
}

void displayFlights() {
  if (flightCount == 0) {
    printf("\nNo flights scheduled.\n");
    return;
  }

  sortFlightsByDepartureTime();

  printf("\n%-5s %-15s %-12s %-12s %-10s %-10s %-10s %s\n", "ID", "Airline",
         "Departure", "Destination", "Dep.Time", "Arr.Time", "Status",
         "Runway");
  printf("----------------------------------------------------------------\n");

  for (int i = 0; i < flightCount; i++) {
    printf("%-5d %-15s %-12s %-12s %-10s %-10s %-10s %d\n", flights[i].id,
           flights[i].airline, flights[i].departure, flights[i].destination,
           flights[i].departureTime, flights[i].arrivalTime, flights[i].status,
           flights[i].runway);
  }
}

// User Management Functions
void hashpassword(char password[], char hashedpassword[]) {
  for (int i = 0; i < strlen(password); i++) {
    hashedpassword[i] = password[i] ^ 42;
  }
  hashedpassword[strlen(password)] = '\0';
}
void getPassword(char *password) {
  int i = 0;
  char ch;

  while (1) {
    ch = getch(); // Get one character without showing it on screen

    if (ch == 13) {       // If ENTER is pressed
      password[i] = '\0'; // End the password string
      printf("\n");
      break;
    } else if (ch == 8) { // If BACKSPACE is pressed
      if (i > 0) {
        i--;
        printf("\b \b"); // Erase star
      }
    } else if (i < 19 && ch >= 32 &&
               ch <= 126) { // Limit input, allow only printable characters
      password[i++] = ch;
      printf("*"); // Show a star
    }
  }
}
void originalpassword(char hashedpassword[], char originalpassword[]) {
  for (int i = 0; i < strlen(hashedpassword); i++) {
    originalpassword[i] = hashedpassword[i] ^ 42;
  }
  originalpassword[strlen(hashedpassword)] = '\0';
}

void saveusertofile(struct User user) {
  FILE *file = fopen("users.txt", "a+");
  char hashedpassword[20];
  hashpassword(user.password, hashedpassword);
  fprintf(file, "%s %s %s\n", user.username, hashedpassword, user.role);
  fclose(file);
}

void lockuser(char *username) {
  FILE *lockfile = fopen("locked_users.txt", "a");
  if (!lockfile) {
    printf("Error opening lock file\n");
    return;
  }
  fprintf(lockfile, "%s\n", username);
  fclose(lockfile);
}

int isuserlocked(char *username) {
  FILE *lockfile = fopen("locked_users.txt", "r");
  if (!lockfile)
    return 0;
  char lockeduser[20];
  while (fscanf(lockfile, "%s", lockeduser) != EOF) {
    if (strcmp(lockeduser, username) == 0) {
      fclose(lockfile);
      return 1;
    }
  }
  fclose(lockfile);
  return 0;
}

int isusernameexists(char *username) {
  FILE *file = fopen("users.txt", "r");
  if (!file) {
    return 0;
  }

  struct User user;
  while (fscanf(file, "%s %s %s", user.username, user.password, user.role) !=
         EOF) {
    if (strcmp(user.username, username) == 0) {
      fclose(file);
      return 1;
    }
  }

  fclose(file);
  return 0;
}

void savePassengerToFile(struct Passenger passenger) {
  FILE *file = fopen("passenger_data.txt", "a");
  if (file == NULL) {
    printf("Error opening passenger data file!\n");
    return;
  }
  fprintf(file, "%s,%s,%s,%s\n", passenger.flight_id, passenger.name,
          passenger.seat, passenger.special_requests);
  fclose(file);
}

void displayCrew(Crew crew) {
  printf("Crew ID: %d\n", crew.crew_id);
  printf("Name: %s\n", crew.name);
  printf("Role: %s\n", crew.role);
  printf("Assigned Flight: %d\n", crew.assigned_flight);
  printf("Duty Hours: %d\n\n", crew.duty_hours);
}

int loadCrewData(Crew crew[]) {
  FILE *file = fopen(FILENAME, "r");
  if (file == NULL) {
    printf("Error opening file.\n");
    return 0;
  }

  int i = 0;
  while (fscanf(file, "%d,%49[^,],%19[^,],%d,%d\n", &crew[i].crew_id,
                crew[i].name, crew[i].role, &crew[i].assigned_flight,
                &crew[i].duty_hours) != EOF) {
    i++;
  }
  fclose(file);
  return i;
}

void saveCrewData(Crew crew[], int size) {
  FILE *file = fopen(FILENAME, "w");
  if (file == NULL) {
    printf("Error opening file for saving data.\n");
    return;
  }

  for (int i = 0; i < size; i++) {
    fprintf(file, "%d,%s,%s,%d,%d\n", crew[i].crew_id, crew[i].name,
            crew[i].role, crew[i].assigned_flight, crew[i].duty_hours);
  }
  fclose(file);
}

void addCrewMember(Crew crew[], int *size) {
  Crew newCrew;
  printf("Enter Crew ID: ");
  scanf("%d", &newCrew.crew_id);
  getchar(); // To consume the newline character

  printf("Enter Name: ");
  fgets(newCrew.name, sizeof(newCrew.name), stdin);
  newCrew.name[strcspn(newCrew.name, "\n")] = '\0'; // Remove newline character

  printf("Enter Role: ");
  fgets(newCrew.role, sizeof(newCrew.role), stdin);
  newCrew.role[strcspn(newCrew.role, "\n")] = '\0';

  printf("Enter Assigned Flight: ");
  scanf("%d", &newCrew.assigned_flight);

  printf("Enter Duty Hours: ");
  scanf("%d", &newCrew.duty_hours);

  crew[*size] = newCrew;
  (*size)++;
  saveCrewData(crew, *size);
  printf("Crew member added successfully!\n");
}

void editCrewMember(Crew crew[], int size) {
  int id, found = 0;
  printf("Enter Crew ID to edit: ");
  scanf("%d", &id);

  for (int i = 0; i < size; i++) {
    if (crew[i].crew_id == id) {
      found = 1;
      printf("Editing Crew Member with ID: %d\n", id);
      printf("Enter New Name: ");
      getchar(); // To consume the newline character
      fgets(crew[i].name, sizeof(crew[i].name), stdin);
      crew[i].name[strcspn(crew[i].name, "\n")] =
          '\0'; // Remove newline character

      printf("Enter New Role: ");
      fgets(crew[i].role, sizeof(crew[i].role), stdin);
      crew[i].role[strcspn(crew[i].role, "\n")] = '\0';

      printf("Enter New Assigned Flight: ");
      scanf("%d", &crew[i].assigned_flight);

      printf("Enter New Duty Hours: ");
      scanf("%d", &crew[i].duty_hours);

      saveCrewData(crew, size);
      printf("Crew member updated successfully!\n");
      break;
    }
  }

  if (!found) {
    printf("Crew member with ID %d not found.\n", id);
  }
}

void removeCrewMember(Crew crew[], int *size) {
  int id, found = 0;
  printf("Enter Crew ID to remove: ");
  scanf("%d", &id);

  for (int i = 0; i < *size; i++) {
    if (crew[i].crew_id == id) {
      found = 1;
      for (int j = i; j < *size - 1; j++) {
        crew[j] = crew[j + 1];
      }
      (*size)--;
      saveCrewData(crew, *size);
      printf("Crew member with ID %d removed successfully!\n", id);
      break;
    }
  }

  if (!found) {
    printf("Crew member with ID %d not found.\n", id);
  }
}

void searchCrewMember(Crew crew[], int size) {
  int id, found = 0;
  printf("Enter Crew ID to search: ");
  scanf("%d", &id);

  for (int i = 0; i < size; i++) {
    if (crew[i].crew_id == id) {
      found = 1;
      displayCrew(crew[i]);
      break;
    }
  }

  if (!found) {
    printf("Crew member with ID %d not found.\n", id);
  }
}

void displayAllCrew(Crew crew[], int size) {
  if (size == 0) {
    printf("No crew members found.\n");
    return;
  }

  for (int i = 0; i < size; i++) {
    displayCrew(crew[i]);
  }
}
void viewCrewAssignments(Crew crew[], int crewSize) {
  printf(CYAN_COLOR "\n--- Crew Assignments ---\n" RESET_COLOR);
  printf("ID  Name                 Role            Flight   Duty Hours\n");
  printf("---------------------------------------------------------------\n");

  for (int i = 0; i < crewSize; i++) {
    printf("%-3d %-20s %-15s %-8d %d\n", crew[i].crew_id, crew[i].name,
           crew[i].role, crew[i].assigned_flight, crew[i].duty_hours);
  }
}

void assignCrewToFlight(Crew crew[], int *crewSize) {
  Crew newCrew;

  printf("Enter Crew ID: ");
  scanf("%d", &newCrew.crew_id);
  getchar(); // consume newline

  printf("Enter Crew Name: ");
  fgets(newCrew.name, sizeof(newCrew.name), stdin);
  newCrew.name[strcspn(newCrew.name, "\n")] = 0;

  printf("Enter Crew Role: ");
  fgets(newCrew.role, sizeof(newCrew.role), stdin);
  newCrew.role[strcspn(newCrew.role, "\n")] = 0;

  printf("Enter Assigned Flight ID (number): ");
  scanf("%d", &newCrew.assigned_flight);

  printf("Enter Duty Hours: ");
  scanf("%d", &newCrew.duty_hours);

  crew[*crewSize] = newCrew;
  (*crewSize)++; // increase size

  printf("Crew assigned successfully!\n");
}
void addPassenger() {
  struct Passenger newPassenger;

  printf("Enter Flight ID: ");
  fgets(newPassenger.flight_id, 10, stdin);
  newPassenger.flight_id[strcspn(newPassenger.flight_id, "\n")] = 0;

  printf("Enter Passenger Name: ");
  fgets(newPassenger.name, 50, stdin);
  newPassenger.name[strcspn(newPassenger.name, "\n")] = 0;

  printf("Enter Seat Number: ");
  fgets(newPassenger.seat, 5, stdin);
  newPassenger.seat[strcspn(newPassenger.seat, "\n")] = 0;

  printf("Enter Special Requests (if any): ");
  fgets(newPassenger.special_requests, 100, stdin);
  newPassenger.special_requests[strcspn(newPassenger.special_requests, "\n")] =
      0;

  savePassengerToFile(newPassenger);
  printf("Passenger added successfully!\n");
}

void viewPassengers() {
  FILE *file = fopen("passenger_data.txt", "r");
  if (file == NULL) {
    printf("No passenger data found.\n");
    return;
  }

  printf("\n--- Passenger List ---\n");
  printf("Flight  Passenger Name          Seat  Special Requests\n");
  printf("----------------------------------------------------\n");

  struct Passenger passenger;
  char line[200];

  while (fgets(line, sizeof(line), file)) {
    sscanf(line, "%9[^,],%49[^,],%4[^,],%99[^\n]", passenger.flight_id,
           passenger.name, passenger.seat, passenger.special_requests);

    printf("%-7s %-23s %-5s %s\n", passenger.flight_id, passenger.name,
           passenger.seat, passenger.special_requests);
  }
  fclose(file);
}

void registeruser() {
  struct User newuser;
  char secret_code[20];

  printf("Enter username: ");
  scanf("%19s", newuser.username);

  if (isusernameexists(newuser.username)) {
    printf("Username already exists. Try a different one\n");
    return;
  }

  printf("Enter password: ");
  getPassword(newuser.password);

  printf("Enter role (admin/ATC/user): ");
  scanf("%19s", newuser.role);

  if (strcmp(newuser.role, "admin") == 0) {
    printf("Enter admin secret code: ");
    scanf("%19s", secret_code);

    if (strcmp(secret_code, "Admin@123") != 0) {
      printf("Incorrect admin secret code! Registration failed.\n");
      return;
    }
  }

  saveusertofile(newuser);
  printf("Registration successful\n");
}

int loginuser(char *loggedinrole) {
  FILE *file = fopen("users.txt", "r");
  if (!file) {
    printf("Error opening file!\n");
    return 0;
  }
  struct User loginuser;
  char enteredusername[20], enteredpassword[20], decryptedpassword[20];
  int attempts = 0;
  printf("Enter username: ");
  scanf("%s", enteredusername);
  if (isuserlocked(enteredusername)) {
    printf("Your account is locked! Contact Admin\n");
    fclose(file);
    return 0;
  }
  while (attempts < 3) {
    printf("Enter password: ");
    getPassword(enteredpassword);
    rewind(file);
    while (fscanf(file, "%s %s %s", loginuser.username, loginuser.password,
                  loginuser.role) != EOF) {
      originalpassword(loginuser.password, decryptedpassword);
      if (strcmp(loginuser.username, enteredusername) == 0 &&
          strcmp(decryptedpassword, enteredpassword) == 0) {
        strcpy(loggedinrole, loginuser.role);
        fclose(file);
        printf("Login successful\n");
        return 1;
      }
    }
    attempts++;
    printf("Invalid login. Attempts left: %d\n", 3 - attempts);
  }
  lockuser(enteredusername);
  printf("Too many attempts. Your account is locked\n");
  fclose(file);
  return 0;
}

void viewlockedusers() {
  FILE *lockfile = fopen("locked_users.txt", "r");
  if (!lockfile) {
    printf("No locked users found.\n");
    return;
  }
  int found = 0;
  char lockeduser[20];
  printf("\n--- Locked Users ---\n");
  while (fscanf(lockfile, "%s", lockeduser) != EOF) {
    printf("%s\n", lockeduser);
    found = 1;
  }
  fclose(lockfile);
  if (found == 0)
    printf("No locked users found.\n");
}

void unlockuser() {
  char unlockusername[20];
  printf("Enter username to unlock: ");
  scanf("%19s", unlockusername);
  FILE *lockfile = fopen("locked_users.txt", "r");
  FILE *tempfile = fopen("temp_locked.txt", "w");
  if (!lockfile || !tempfile) {
    printf("Error opening files!\n");
    return;
  }
  char lockeduser[20];
  int found = 0;
  while (fscanf(lockfile, "%s", lockeduser) != EOF) {
    if (strcmp(lockeduser, unlockusername) == 0) {
      printf("User %s has been unlocked successfully!\n", unlockusername);
      found = 1;
    } else {
      fprintf(tempfile, "%s\n", lockeduser);
    }
  }
  fclose(lockfile);
  fclose(tempfile);
  if (!found) {
    printf("User not found in locked list.\n");
  }
  remove("locked_users.txt");
  rename("temp_locked.txt", "locked_users.txt");
}

void updatepassword() {
  FILE *file = fopen("users.txt", "r");
  FILE *tempFile = fopen("temp.txt", "w");

  if (!file || !tempFile) {
    printf("Error opening files!\n");
    return;
  }

  struct User user;
  char inputusername[20], oldpassword[20], newpassword[20],
      hashedOldPassword[20], hashedNewPassword[20];

  printf("Enter your username: ");
  scanf("%19s", inputusername);

  int found = 0, passwordCorrect = 0;

  while (fscanf(file, "%s %s %s", user.username, user.password, user.role) !=
         EOF) {
    if (strcmp(user.username, inputusername) == 0) {
      printf("Enter old password: ");
      getPassword(oldpassword);

      hashpassword(oldpassword, hashedOldPassword);

      if (strcmp(hashedOldPassword, user.password) == 0) {
        passwordCorrect = 1;
        printf("Enter new password: ");
        scanf("%19s", newpassword);

        hashpassword(newpassword, hashedNewPassword);
        strcpy(user.password, hashedNewPassword);
        found = 1;
      } else {
        printf("Incorrect password!\n");
      }
    }
    fprintf(tempFile, "%s %s %s\n", user.username, user.password, user.role);
  }

  fclose(file);
  fclose(tempFile);
  remove("users.txt");
  rename("temp.txt", "users.txt");

  if (found && passwordCorrect) {
    printf("Password updated successfully! Please log in again.\n");
  } else if (!found) {
    printf("User not found!\n");
  }
}

void deleteuser() {
  char deleteusername[20], role[20];
  printf("Enter your role: ");
  scanf("%19s", role);
  if (strcmp(role, "admin") != 0) {
    printf("Access denied\n");
    return;
  }
  printf("Enter username to delete: ");
  scanf("%19s", deleteusername);
  struct User user;
  FILE *file = fopen("users.txt", "r");
  FILE *tempfile = fopen("temp.txt", "w");
  if (!file || !tempfile) {
    printf("Error opening files!\n");
    return;
  }
  int found = 0;
  while (fscanf(file, "%s %s %s", user.username, user.password, user.role) !=
         EOF) {
    if (strcmp(user.username, deleteusername) == 0) {
      found = 1;
    } else {
      fprintf(tempfile, "%s %s %s\n", user.username, user.password, user.role);
    }
  }
  fclose(file);
  fclose(tempfile);
  remove("users.txt");
  rename("temp.txt", "users.txt");
  if (found) {
    printf("User deleted successfully\n");
  } else {
    printf("User not found\n");
  }
}

void adduser() {
  char role[20];
  printf("Enter your role: ");
  scanf("%19s", role);
  if (strcmp(role, "admin") != 0) {
    printf("Access denied\n");
    return;
  }
  struct User newuser;
  printf("Enter New Username: ");
  scanf("%19s", newuser.username);
  if (isusernameexists(newuser.username)) {
    printf("Username already exists. Try a different one\n");
    return;
  }

  printf("Enter Password: ");

  getPassword(newuser.password);
  printf("Enter Role (admin/ATC/user): ");
  scanf("%19s", newuser.role);

  saveusertofile(newuser);
  printf("User added successfully!\n");
}

// Report and Output Functions
void initializeRunways() {
  for (int i = 0; i < MAX_RUNWAYS; i++) {
    runways[i].runway_id = i + 1;
    strcpy(runways[i].status, "Available");
  }
  printf("Runways initialized successfully!\n");
}

void displayFlightSchedule() {
  printf("\nFlight Schedule:\n");
  printf(RED_COLOR
         "ID | Airline | Departure -> Destination | Departure Time -> Arrival "
         "Time | Status | Runway\n" RESET_COLOR);
  printf("---------------------------------------------------------------------"
         "-----------------\n");
  for (int i = 0; i < flightCount; i++) {
    printf("%d | %s | %s -> %s | %s -> %s | %s | %d\n", flights[i].id,
           flights[i].airline, flights[i].departure, flights[i].destination,
           flights[i].departureTime, flights[i].arrivalTime, flights[i].status,
           flights[i].runway);
  }
}

void generateFlightReport() {
  FILE *file = fopen("flight_schedule_report.txt", "w");
  if (!file) {
    printf("Error opening report file!\n");
    return;
  }
  fprintf(file, "Flight Schedule Report\n");
  fprintf(file, "---------------------------------------------\n");
  fprintf(file, "%-5s %-15s %-15s %-15s %-10s\n", "ID", "Airline", "Departure",
          "Destination", "Status");
  fprintf(file, "---------------------------------------------\n");

  for (int i = 0; i < flightCount; i++) {
    fprintf(file, "%-5d %-15s %-15s %-15s %-10s\n", flights[i].id,
            flights[i].airline, flights[i].departure, flights[i].destination,
            flights[i].status);
  }
  fclose(file);
  printf("Flight report generated successfully!\n");
}

void generateDelayReport() {
  FILE *file = fopen("delayed_flights.txt", "w");
  if (!file) {
    printf("Error opening file!\n");
    return;
  }
  fprintf(file, "Delayed & Canceled Flights Report\n");
  fprintf(file, "----------------------------------\n");

  for (int i = 0; i < flightCount; i++) {
    if (strcmp(flights[i].status, "Delayed") == 0 ||
        strcmp(flights[i].status, "Cancelled") == 0) {
      fprintf(file, "%d, %s, %s, %s, %s\n", flights[i].id, flights[i].airline,
              flights[i].departure, flights[i].destination, flights[i].status);
    }
  }
  fclose(file);
  printf("Delay report generated successfully!\n");
}

void flightSummary() {
  int onTime = 0, delayed = 0, cancelled = 0, emergency = 0, adjusted = 0;

  for (int i = 0; i < flightCount; i++) {
    if (strcmp(flights[i].status, "On Time") == 0) {
      onTime++;
    } else if (strcmp(flights[i].status, "Delayed") == 0) {
      delayed++;
    } else if (strcmp(flights[i].status, "Cancelled") == 0) {
      cancelled++;
    } else if (strcmp(flights[i].status, "Emergency") == 0) {
      emergency++;
    } else if (strcmp(flights[i].status, "Adjusted") == 0) {
      adjusted++;
    }
  }

  FILE *file = fopen("Flight_Summary.txt", "w");
  if (!file) {
    printf("Error opening file!\n");
    return;
  }
  fprintf(file, "Flight Summary Report\n");
  fprintf(file, "=====================\n");
  fprintf(file, "On-Time Flights: %d\n", onTime);
  fprintf(file, "Delayed Flights: %d\n", delayed);
  fprintf(file, "Cancelled Flights: %d\n", cancelled);
  fprintf(file, "Emergency Flights: %d\n", emergency);
  fprintf(file, "Adjusted Flights: %d\n", adjusted);
  fprintf(file, "Total Flights: %d\n", flightCount);

  fclose(file);
  printf("Flight Summary Report generated successfully!\n");
}

void generateRunwayReport() {
  FILE *file = fopen("Runway_Report.txt", "w");
  if (!file) {
    printf("Error opening file!\n");
    return;
  }

  fprintf(file, "Runway Usage Report\n");
  fprintf(file, "====================\n");
  fprintf(file, "Runway ID | Status | Flight Count\n");

  for (int i = 0; i < MAX_RUNWAYS; i++) {
    int flightCount = 0;
    for (int j = 0; j < flightCount; j++) {
      if (flights[j].runway == runways[i].runway_id) {
        flightCount++;
      }
    }
    fprintf(file, "%d | %s | %d\n", runways[i].runway_id, runways[i].status,
            flightCount);
  }
  fclose(file);
  printf("Runway Usage Report generated successfully!\n");
}

// Emergency System Functions
void init_event_buffer(EventBuffer *buffer) {
  buffer->head = 0;
  buffer->tail = 0;
  sem_init(&buffer->mutex, 0, 1);
}

// Check if flight ID exists in the dataset
int is_valid_flight_id(int flight_id) {
  for (int i = 0; i < flightCount; i++) {
    if (flights[i].id == flight_id) {
      return 1; // Found
    }
  }
  return 0; // Not found
}

// Emergency handler function
void handle_emergency(EmergencyEvent event) {
  printf(GREEN_COLOR "\n=== EMERGENCY REPORT ===\n" RESET_COLOR);
  printf("Event ID: %d\n", event.event_id);
  printf("Flight ID: %d\n", event.flight_id);
  printf("Type: ");
  switch (event.emergency_type) {
  case 1:
    printf("Mechanical");
    break;
  case 2:
    printf("Medical");
    break;
  case 3:
    printf("Weather");
    break;
  case 4:
    printf("Security");
    break;
  default:
    printf("Unknown");
    break;
  }
  printf("\nSeverity: %d/5\n", event.severity);
  printf("Timestamp: %s", ctime(&event.timestamp));
  printf("Action: %s\n", event.action);

  // Store emergency in the log
  emergency_logs[emergency_log_count] = event;
  emergency_log_count++;

  // Update flight status to Emergency
  for (int i = 0; i < flightCount; i++) {
    if (flights[i].id == event.flight_id) {
      strcpy(flights[i].status, "Emergency");

      // If flight is not already on emergency runway, prepare for rescheduling
      if (flights[i].runway != 3) {
        printf("Flight %d needs to be rescheduled to emergency runway.\n",
               event.flight_id);
      }
      break;
    }
  }
}

// Event detection thread (now user-driven)
void *event_detection_thread(void *arg) {
  EventBuffer *buffer = (EventBuffer *)arg;
  char input[10];

  while (1) {
    printf("\nPress Enter to report an emergency (or 'q' to quit)...");
    fgets(input, sizeof(input), stdin);

    if (strcmp(input, "q\n") == 0) {
      break;
    }

    EmergencyEvent new_event = get_user_input();

    // Add to buffer
    sem_wait(&buffer->mutex);
    buffer->events[buffer->head] = new_event;
    buffer->head = (buffer->head + 1) % EVENT_BUFFER_SIZE;
    sem_post(&buffer->mutex);
  }
  return NULL;
}

// Event processing thread
void *event_processing_thread(void *arg) {
  EventBuffer *buffer = (EventBuffer *)arg;

  while (1) {
    sem_wait(&buffer->mutex);
    if (buffer->tail != buffer->head) {
      EmergencyEvent current = buffer->events[buffer->tail];
      buffer->tail = (buffer->tail + 1) % EVENT_BUFFER_SIZE;
      sem_post(&buffer->mutex);

      // Process the event
      handle_emergency(current);
    } else {
      sem_post(&buffer->mutex);
      usleep(100000); // Sleep briefly if no events
    }
  }
  return NULL;
}

// Display all emergency reports
void display_emergency_reports() {
  if (emergency_log_count == 0) {
    printf("\n--- No Emergency Reports Available ---\n");
    return;
  }

  printf("\n--- Emergency Reports (%d total) ---\n", emergency_log_count);
  printf("%-5s %-10s %-15s %-10s %-10s %-30s\n", "Event", "Flight", "Time",
         "Type", "Severity", "Action");
  printf("---------------------------------------------------------------------"
         "----\n");

  for (int i = 0; i < emergency_log_count; i++) {
    EmergencyEvent event = emergency_logs[i];
    char time_str[20];
    strftime(time_str, sizeof(time_str), "%H:%M:%S",
             localtime(&event.timestamp));

    char type_str[15];
    switch (event.emergency_type) {
    case 1:
      strcpy(type_str, "Mechanical");
      break;
    case 2:
      strcpy(type_str, "Medical");
      break;
    case 3:
      strcpy(type_str, "Weather");
      break;
    case 4:
      strcpy(type_str, "Security");
      break;
    default:
      strcpy(type_str, "Unknown");
      break;
    }

    printf("%-5d %-10d %-15s %-10s %-10d %-30s\n", event.event_id,
           event.flight_id, time_str, type_str, event.severity, event.action);
  }
}

void displayRunwayAllocation() {
  printf("\n--- Runway Allocation Report ---\n");
  printf("\n--- Runway 1 (Normal Operations) ---\n");
  for (int i = 0; i < flightCount; i++) {
    if (flights[i].runway == 1) {
      printf("Flight %d (%s) from %s to %s | Status: %s\n", flights[i].id,
             flights[i].airline, flights[i].departure, flights[i].destination,
             flights[i].status);
    }
  }

  printf("\n--- Runway 2 (Normal Operations) ---\n");
  for (int i = 0; i < flightCount; i++) {
    if (flights[i].runway == 2) {
      printf("Flight %d (%s) from %s to %s | Status: %s\n", flights[i].id,
             flights[i].airline, flights[i].departure, flights[i].destination,
             flights[i].status);
    }
  }

  printf("\n--- Runway 3 (Emergency Only) ---\n");
  for (int i = 0; i < flightCount; i++) {
    if (flights[i].runway == 3) {
      printf("** EMERGENCY FLIGHT **\n");
      printf("Flight %d (%s) from %s to %s | Status: %s\n", flights[i].id,
             flights[i].airline, flights[i].departure, flights[i].destination,
             flights[i].status);
    }
  }
}

void analyzeDelays() {
  printf("\n--- Delay Analysis ---\n");
  int delayed_count = 0;

  for (int i = 0; i < flightCount; i++) {
    if (flights[i].delay_minutes > 0) {
      delayed_count++;

      // Calculate new departure time with delay
      int new_hours = timeToMinutes(flights[i].departureTime) / 60;
      int new_minutes = timeToMinutes(flights[i].departureTime) % 60;

      printf("Flight %d delayed by %d minutes. Original departure: %s, Current "
             "status: %s\n",
             flights[i].id, flights[i].delay_minutes, flights[i].departureTime,
             flights[i].status);
    }
  }

  if (delayed_count == 0) {
    printf("No delayed flights at this time.\n");
  }
}

// Main Menu Function for User Module
void userMenu() {
  int choice;
  do {
    printf(MAGENTA_COLOR "\n=== USER PANEL ===\n" RESET_COLOR);
    printf(BLUE_COLOR "1. Update Password\n");
    printf("2. Display Flight Schedule\n");
    printf("3. Logout\n");
    printf("Enter choice (1-3): " RESET_COLOR);

    if (scanf("%d", &choice) != 1) {
      printf("Invalid input!\n");
      clearInputBuffer();
      continue;
    }
    clearInputBuffer();

    switch (choice) {
    case 1:
      updatepassword();
      break;
    case 2:
      displayFlightSchedule();
      break;
    case 3:
      return; // Logout
    default:
      printf("Invalid choice! Please enter 1-3.\n");
    }
  } while (choice != 3);
}

// Main Menu Function for ATC
void atcMenu() {
  int choice;
  do {
    printf(MAGENTA_COLOR "\n=== AIR TRAFFIC CONTROL PANEL ===\n" RESET_COLOR);
    printf(BLUE_COLOR "1. Crew Management\n");
    printf("2. Passenger Management\n");
    printf("3. Emergency Management\n");
    printf("4. Reporting\n");
    printf("5. Update Password\n");
    printf("6. Display Flight Schedule\n");
    printf("7. Logout\n");
    printf("Enter choice (1-7): " RESET_COLOR);

    if (scanf("%d", &choice) != 1) {
      printf("Invalid input!\n");
      clearInputBuffer();
      continue;
    }
    clearInputBuffer();

    switch (choice) {
    case 1: {
      // Crew Management Submenu

      Crew crew[100]; // Array to store up to 100 crew members
      int crewSize = 0;
      crewSize = loadCrewData(crew);
      int crewChoice;
      do {
        printf("\n=== CREW MANAGEMENT ===\n");

        printf("1. View Crew Assignments\n");
        printf("2. Back to Main Menu\n");
        printf("Enter choice (1-2): ");

        if (scanf("%d", &crewChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (crewChoice) {

        case 1:
          viewCrewAssignments(crew, crewSize);
          ;
          break;
        case 2:
          break;
        default:
          printf("Invalid choice! Please enter 1-2.\n");
        }
      } while (crewChoice != 2);
      break;
    }
    case 2: {
      // Passenger Management Submenu
      int passengerChoice;
      do {
        printf("\n=== PASSENGER MANAGEMENT ===\n");

        printf("1. View Passengers\n");
        printf("2. Back to Main Menu\n");
        printf("Enter choice (1-2): ");

        if (scanf("%d", &passengerChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (passengerChoice) {

        case 1:
          viewPassengers();
          break;
        case 2:
          break;
        default:
          printf("Invalid choice! Please enter 1-2.\n");
        }
      } while (passengerChoice != 2);
      break;
    }
    case 3: {
      // Emergency Management Submenu
      int emergencyChoice;
      do {
        printf(RED_COLOR "\n=== EMERGENCY MANAGEMENT ===\n");
        printf("1. Emergency Landing\n");
        printf("2. Allocate Runways\n");
        printf("3. Display Runway Allocation\n");
        printf("4. Analyze Delays\n");
        printf("5. Back to Main Menu\n");
        printf("Enter choice (1-5): " RESET_COLOR);

        if (scanf("%d", &emergencyChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (emergencyChoice) {
        case 1:
          emergencyLanding();
          break;
        case 2:
          allocateRunwaysWithTimeAdjustment();
          break;
        case 3:
          displayRunwayAllocation();
          break;
        case 4:
          analyzeDelays();
          break;
        case 5:
          break;
        default:
          printf("Invalid choice! Please enter 1-5.\n");
        }
      } while (emergencyChoice != 5);
      break;
    }
    case 4: {
      // Reporting Submenu
      int reportChoice;
      do {
        printf("\n=== REPORTING ===\n");
        printf("1. Generate Flight Report\n");
        printf("2. Generate Delay Report\n");
        printf("3. Generate Flight Summary\n");

        printf("4. Report Emergency\n"); // New option
        printf("5. Display Emergency Reports\n");
        printf("6. Back to Main Menu\n");
        printf("Enter choice (1-6): ");

        if (scanf("%d", &reportChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (reportChoice) {
        case 1:
          generateFlightReport();
          break;
        case 2:
          generateDelayReport();
          break;
        case 3:
          flightSummary();
          break;
        case 4: {
          EmergencyEvent new_event = get_user_input();
          handle_emergency(new_event);
        } break;
        case 5:
          display_emergency_reports();
          break;
        case 6:
          break;
        default:
          printf("Invalid choice! Please enter 1-6.\n");
        }
      } while (reportChoice != 6);
      break;
    }
    case 5:
      updatepassword();
      break;
    case 6:
      displayFlightSchedule();
      break;
    case 7:
      return;
    default:
      printf("Invalid choice! Please enter 1-7.\n");
    }
  } while (choice != 7);
}

// Main Menu Function for Admin
void adminMenu() {
  int choice;
  do {
    printf(MAGENTA_COLOR "\n=== ADMIN PANEL ===\n" RESET_COLOR);
    printf(BLUE_COLOR "1. User Management\n");
    printf("2. Flight Management\n");
    printf("3. Runway Management\n");
    printf("4. Crew Management\n");
    printf("5. Passenger Management\n");
    printf("6. Emergency Management\n");
    printf("7. Reporting\n");
    printf("8. Update Password\n");
    printf("9. Logout\n");
    printf("Enter choice (1-9): " RESET_COLOR);

    if (scanf("%d", &choice) != 1) {
      printf("Invalid input!\n");
      clearInputBuffer();
      continue;
    }
    clearInputBuffer();

    switch (choice) {
    case 1: {
      // User Management Submenu
      int userChoice;
      do {
        printf("\n=== USER MANAGEMENT ===\n");
        printf("1. Add User\n");
        printf("2. Delete User\n");
        printf("3. View Locked Users\n");
        printf("4. Unlock User\n");
        printf("5. Back to Main Menu\n");
        printf("Enter choice (1-5): ");

        if (scanf("%d", &userChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (userChoice) {
        case 1:
          adduser();
          break;
        case 2:
          deleteuser();
          break;
        case 3:
          viewlockedusers();
          break;
        case 4:
          unlockuser();
          break;
        case 5:
          break;
        default:
          printf("Invalid choice! Please enter 1-5.\n");
        }
      } while (userChoice != 5);
      break;
    }
    case 2: {
      // Flight Management Submenu
      int flightChoice;
      do {
        printf(GREEN_COLOR "\n=== FLIGHT MANAGEMENT ===\n");
        printf("1. View Flights\n");
        printf("2. Add Flight\n");
        printf("3. Update Flight\n");
        printf("4. Delete Flight\n");
        printf("5. Back to Main Menu\n");
        printf("Enter choice (1-5): " RESET_COLOR);

        if (scanf("%d", &flightChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (flightChoice) {
        case 1:
          displayFlights();
          break;
        case 2:
          addFlight();
          break;
        case 3:
          updateFlight();
          break;
        case 4:
          deleteFlight();
          break;
        case 5:
          break;
        default:
          printf("Invalid choice! Please enter 1-5.\n");
        }
      } while (flightChoice != 5);
      break;
    }
    case 3: {
      // Runway Management Submenu
      int runwayChoice;
      do {
        printf("\n=== RUNWAY MANAGEMENT ===\n");
        printf("1. Allocate Runways\n");
        printf("2. Display Runway Allocation\n");
        printf("3. Analyze Delays\n");
        printf("4. Back to Main Menu\n");
        printf("Enter choice (1-4): ");

        if (scanf("%d", &runwayChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (runwayChoice) {
        case 1:
          allocateRunwaysWithTimeAdjustment();
          break;
        case 2:
          displayRunwayAllocation();
          break;
        case 3:
          analyzeDelays();
          break;
        case 4:
          break;
        default:
          printf("Invalid choice! Please enter 1-5.\n");
        }
      } while (runwayChoice != 4
      );
      break;
    }
    case 4: {
      // Crew Management Submenu
      int crewChoice;
      Crew crew[100]; // Array to store up to 100 crew members
      int crewSize = 0;
      crewSize = loadCrewData(crew);
      do {
        printf(RED_COLOR "\n=== CREW MANAGEMENT ===\n");
        printf("1. Add Crew \n");
        printf("2. delete Crew \n");
        printf("3. update Crew \n");
        printf("4. search Crew \n");
        printf("5. Assign Crew to Flight\n");
        printf("6. View Crew Assignments\n");
        printf("7. Back to Main Menu\n");
        printf("Enter choice (1-7): " RESET_COLOR);

        if (scanf("%d", &crewChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (crewChoice) {
        case 1:
          addCrewMember(crew, &crewSize);
          break;
        case 3:
          editCrewMember(crew, crewSize);
          break;
        case 2:
          removeCrewMember(crew, &crewSize);
          break;
        case 4:
          searchCrewMember(crew, crewSize);
          break;
        case 5:
          assignCrewToFlight(crew, &crewSize);
          break;
        case 6:
          viewCrewAssignments(crew, crewSize);
          break;
        case 7:
          break;
        default:
          printf("Invalid choice! Please enter 1-7.\n");
        }
      } while (crewChoice != 7);
      break;
    }
    case 5: {
      // Passenger Management Submenu
      int passengerChoice;
      do {
        printf(BLUE_COLOR "\n=== PASSENGER MANAGEMENT ===\n");
        printf("1. Add Passenger\n");
        printf("2. View Passengers\n");
        printf("3. Back to Main Menu\n");
        printf("Enter choice (1-3): " RESET_COLOR);

        if (scanf("%d", &passengerChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (passengerChoice) {
        case 1:
          addPassenger();
          break;
        case 2:
          viewPassengers();
          break;
        case 3:
          break;
        default:
          printf("Invalid choice! Please enter 1-3.\n");
        }
      } while (passengerChoice != 3);
      break;
    }
    case 6: {
      // Emergency Management Submenu
      int emergencyChoice;
      do {
        printf(RED_COLOR "\n=== EMERGENCY MANAGEMENT ===\n");
        printf("1. Emergency Landing\n");
        printf("2. View Emergency Reports\n");
        printf("3. Back to Main Menu\n");
        printf("Enter choice (1-3): " RESET_COLOR);

        if (scanf("%d", &emergencyChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (emergencyChoice) {
        case 1:
          emergencyLanding();
          break;
        case 2:
          display_emergency_reports();
          break;
        case 3:
          break;
        default:
          printf("Invalid choice! Please enter 1-3.\n");
        }
      } while (emergencyChoice != 3);
      break;
    }
    case 7: {
      // Reporting Submenu
      int reportChoice;
      do {
        printf(GREEN_COLOR "\n=== REPORTING ===\n");
        printf("1. Generate Flight Report\n");
        printf("2. Generate Delay Report\n");
        printf("3. Generate Flight Summary\n");
        printf("4. Report emergency\n");
        printf("5. display emergency reports\n");
        printf("6. Back to Main Menu\n");
        printf("Enter choice (1-6): " RESET_COLOR);

        if (scanf("%d", &reportChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
        }
        clearInputBuffer();

        switch (reportChoice) {
        case 1:
          generateFlightReport();
          break;
        case 2:
          generateDelayReport();
          break;
        case 3:
          flightSummary();
          break;
        case 4: {
          EmergencyEvent new_event = get_user_input();
          handle_emergency(new_event);
        } break;
        case 5:
          display_emergency_reports();
          break;
        case 6:
          break;
        default:
          printf("Invalid choice! Please enter 1-6.\n");
        }
      } while (reportChoice != 6);
      break;
    }
    case 8:
      updatepassword();
      break;
    case 9:
      return;
    default:
      printf("Invalid choice! Please enter 1-8.\n");
    }
  } while (choice != 9);
}
void printMovingWelcome() {
  const char* welcomeLines[] = {
      "****************************************",
      "*                                      *",
      "*     WELCOME TO AIR TRAFFIC SYSTEM    *",
      "*                                      *",
      "****************************************",
      NULL
  };

  printf("\033[2J");  // Clear screen
  printf("\033[H");   // Move cursor to home
  printf("\033[1;33m"); // Yellow color

  int i = 0;
  while (welcomeLines[i] != NULL) {
      printf("%s\n", welcomeLines[i]);
      fflush(stdout);
      usleep(300000); // 300 milliseconds between lines
      i++;
  }

  printf("\033[0m"); // Reset color
  sleep(1); // Small pause after printing
}

int main() {
  loadFlights();
  initializeRunways();
  init_event_buffer(&eventBuffer);

  // Create thread for event processing
  pthread_t processor_thread;
  pthread_create(&processor_thread, NULL, event_processing_thread, &eventBuffer);

  // Show moving welcome
  printMovingWelcome(); 

  int loginChoice;

  while (1) {
      printf("\n\033[1;34m"); // Blue color
      printf("1. Login\n");
      printf("2. Register\n");
      printf("3. Exit\n");
      printf("Enter choice (1-3): ");
      printf("\033[0m"); // Reset color

      if (scanf("%d", &loginChoice) != 1) {
          printf("Invalid input!\n");
          clearInputBuffer();
          continue;
      }
      clearInputBuffer();

      switch (loginChoice) {
          case 1:
              if (loginuser(currentUserRole)) {
                  if (strcmp(currentUserRole, "admin") == 0) {
                      adminMenu();
                  } else if (strcmp(currentUserRole, "ATC") == 0) {
                      atcMenu();
                  } else {
                      userMenu();
                  }
              }
              break;
          case 2:
              registeruser();
              break;
          case 3:
              saveFlights();
              printf("\033[1;34mThank you for using Air Traffic Control System! Goodbye!\033[0m\n");

              return 0;
          default:
              printf("Invalid choice! Please enter 1-3.\n");
      }
  }

  return 0;
}