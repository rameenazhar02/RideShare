// RideShare - ride booking app like inDrive (OOP semester project)
// Passenger chooses pickup, drop-off, vehicle and his own price. Drivers send offers.
// Ride status: OPEN -> ACCEPTED -> ONGOING -> COMPLETED, or CANCELLED

#include <windows.h>
#include <string>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <cstdlib>
using namespace std;

// helper functions
string toText(double v) { ostringstream o; o << v; return o.str(); }
string money(double v)  { return "Rs " + toText(floor(v + 0.5)); }
double roundTo10(double v) { return floor(v / 10 + 0.5) * 10; }

// ---------------- PART 1: USERS ----------------
// abstract base class, we never make a plain User object
class User {
private:                                   // encapsulation
    int id, ratingCount;
    string name;
    double ratingSum;
public:
    User(int i, string n) : id(i), ratingCount(0), name(n), ratingSum(0) {}
    virtual ~User() {}
    int getId() const       { return id; }
    string getName() const  { return name; }
    void setRating(double sum, int count) { ratingSum = sum; ratingCount = count; }
    void addRating(int stars) { ratingSum += stars; ratingCount++; }
    string ratingText() const {
        if (ratingCount == 0) return "New";
        return toText(floor(ratingSum / ratingCount * 10 + 0.5) / 10);   
    }
    // pure virtual, so every child class has to write it
    virtual string getRole() const = 0;
    // virtual functions, child classes can override them
    virtual int getVehicle() const { return -1; }        // -1 = no vehicle
    virtual bool isAI() const { return false; }
    virtual double decidePrice(double suggested, double offered) const { return 0; }
    // saves one line in users.txt
    void save(ofstream& out) const {
        out << getRole() << " " << id << " " << getVehicle() << " " << extra() << " "
            << ratingSum << " " << ratingCount << " " << name << "\n";
    }
    virtual double extra() const { return 0; }           // AI driver saves greed here
    static User* load(ifstream& in);                     // body is below the child classes
};

class Passenger : public User {                          // inheritance
public:
    Passenger(int i, string n) : User(i, n) {}
    string getRole() const { return "Passenger"; }
};

class Driver : public User {
private:
    int vehicle;                                         // 0 Bike, 1 Rickshaw, 2 Car, 3 AC Car
public:
    Driver(int i, string n, int v) : User(i, n), vehicle(v) {}
    string getRole() const { return "Driver"; }
    int getVehicle() const { return vehicle; }
};


class AIDriver : public Driver {                    
private:
    double greed;
public:
    AIDriver(int i, string n, int v, double g) : Driver(i, n, v), greed(g) {}
    string getRole() const { return "AIDriver"; }
    bool isAI() const { return true; }
    double extra() const { return greed; }
    double decidePrice(double suggested, double offered) const {
        double ask = roundTo10(suggested * greed);
        if (offered >= ask) return offered;              // price is ok
        return ask;                                      // counter offer
    }
};

// reads one line from users.txt and makes the right object
User* User::load(ifstream& in) {
    string role, name;
    int id, vehicle, count;
    double extra, sum;
    if (!(in >> role >> id >> vehicle >> extra >> sum >> count)) return NULL;
    getline(in >> ws, name);
    User* u;
    if (role == "Passenger") u = new Passenger(id, name);
    else if (role == "Driver") u = new Driver(id, name, vehicle);
    else u = new AIDriver(id, name, vehicle, extra);
    u->setRating(sum, count);
    return u;
}

// ---------------- PART 2: RIDE ----------------
// a place in Lahore, x and y are in km
class Place {
private:
    string name;
    double x, y;
public:
    Place() : x(0), y(0) {}                                  // needed for the array
    Place(string n, double px, double py) : name(n), x(px), y(py) {}
    string getName() const { return name; }
    double getX() const { return x; }
    double getY() const { return y; }
    // distance with Pythagoras, x 1.3 because roads are not straight
    double distanceTo(const Place& p) const {
        double dx = x - p.x, dy = y - p.y;
        return floor(sqrt(dx * dx + dy * dy) * 1.3 * 10 + 0.5) / 10;   // 1 decimal
    }
};

// fare list, all functions are static
class Fare {
public:
    static string vehicleName(int v) { string n[4] = {"Bike", "Rickshaw", "Car", "AC Car"}; return n[v]; }
    static double base(int v)  { double b[4] = {50, 70, 100, 150}; return b[v]; }
    static double perKm(int v) { double p[4] = {22, 32, 45, 60};   return p[v]; }
    static double suggest(int v, double km) { return base(v) + perKm(v) * km; }
};

// offer from one driver
class Offer {
private:
    int driverId;
    double price;
public:
    Offer() : driverId(0), price(0) {}                       // needed for the array
    Offer(int d, double p) : driverId(d), price(p) {}
    int getDriverId() const  { return driverId; }
    double getPrice() const  { return price; }
    void setPrice(double p)  { price = p; }
    // operator overloading: cheaper offer is "smaller"
    bool operator<(const Offer& o) const { return price < o.price; }
};

enum Status { OPEN, ACCEPTED, ONGOING, COMPLETED, CANCELLED };

class Ride {
private:
    int id, passengerId, driverId, from, to, vehicle, status, rating;
    double km, offeredFare, finalFare;
    Offer offers[10];                                        // max 10 offers
    int offerCount;                                          // offers used
public:
    Ride(int i, int p, int f, int t, int v, double k, double fare)
        : id(i), passengerId(p), driverId(0), from(f), to(t), vehicle(v), status(OPEN),
          rating(0), km(k), offeredFare(fare), finalFare(0), offerCount(0) {}
    int getId() const          { return id; }
    int getPassengerId() const { return passengerId; }
    int getDriverId() const    { return driverId; }
    int getFrom() const        { return from; }
    int getTo() const          { return to; }
    int getVehicle() const     { return vehicle; }
    int getStatus() const      { return status; }
    int getRating() const      { return rating; }
    double getKm() const       { return km; }
    double getOfferedFare() const { return offeredFare; }
    double getFinalFare() const   { return finalFare; }
    bool isActive() const { return status == OPEN || status == ACCEPTED || status == ONGOING; }
    int getOfferCount() const   { return offerCount; }
    Offer getOffer(int i) const { return offers[i]; }
    // bubble sort, cheapest offer comes first
    void sortOffers() {
        for (int i = 0; i < offerCount; i++)
            for (int j = 0; j + 1 < offerCount - i; j++)
                if (offers[j + 1] < offers[j]) { Offer t = offers[j]; offers[j] = offers[j + 1]; offers[j + 1] = t; }
    }
    Offer* findOffer(int driver) {
        for (int i = 0; i < offerCount; i++)
            if (offers[i].getDriverId() == driver) return &offers[i];
        return NULL;
    }
    void addOffer(int driver, double price) {     // same driver again = update price
        Offer* old = findOffer(driver);
        if (old != NULL) old->setPrice(price);
        else if (offerCount < 10) offers[offerCount++] = Offer(driver, price);
    }
    void accept(int driver, double price) { driverId = driver; finalFare = price; status = ACCEPTED; offerCount = 0; }
    void start()    { status = ONGOING; }
    void complete() { status = COMPLETED; }
    void cancel()   { status = CANCELLED; offerCount = 0; }
    void rate(int stars) { rating = stars; }
    static string statusName(int s) { string n[5] = {"OPEN", "ACCEPTED", "ONGOING", "COMPLETED", "CANCELLED"}; return n[s]; }
    // saves one line in rides.txt
    void save(ofstream& out) const {
        out << id << " " << passengerId << " " << driverId << " " << from << " " << to << " "
            << vehicle << " " << km << " " << offeredFare << " " << finalFare << " "
            << status << " " << rating << " " << offerCount;
        for (int i = 0; i < offerCount; i++)
            out << " " << offers[i].getDriverId() << " " << offers[i].getPrice();
        out << "\n";
    }
    static Ride* load(ifstream& in) {
        int i, p, d, f, t, v, s, r, n;
        double k, fare, fin;
        if (!(in >> i >> p >> d >> f >> t >> v >> k >> fare >> fin >> s >> r >> n)) return NULL;
        Ride* ride = new Ride(i, p, f, t, v, k, fare);
        ride->driverId = d; ride->finalFare = fin; ride->status = s; ride->rating = r;
        for (int j = 0; j < n; j++) { int driver; double price; in >> driver >> price; ride->addOffer(driver, price); }
        return ride;
    }
};

// ---------------- PART 3: REPOSITORY (template) ----------------
// stores any type T, we use Repository<User> and Repository<Ride>
// T must have getId(), save() and static load()
template <class T>
class Repository {
private:
    T* items[500];                                           // array of pointers
    int size;                                                // items used
    string fileName;
public:
    Repository(string file) : size(0), fileName(file) {}
    ~Repository() { for (int i = 0; i < size; i++) delete items[i]; }
    void add(T* item) { if (size < 500) items[size++] = item; }
    int count() const { return size; }
    T* at(int i) { return items[i]; }
    T* findById(int id) {
        for (int i = 0; i < size; i++)
            if (items[i]->getId() == id) return items[i];
        return NULL;
    }
    int nextId() const {
        int biggest = 0;
        for (int i = 0; i < size; i++) biggest = max(biggest, items[i]->getId());
        return biggest + 1;
    }
    void save() const {
        ofstream out(fileName.c_str());
        for (int i = 0; i < size; i++) items[i]->save(out);
    }
    void load() {
        ifstream in(fileName.c_str());
        T* item;
        while (size < 500 && (item = T::load(in)) != NULL) items[size++] = item;
    }
};

// ---------------- PART 4: RIDESHARE ----------------
// all rules are here. functions return "" if ok, otherwise an error message
class RideShare {
private:
    Repository<User> users;
    Repository<Ride> rides;
    Place places[9];                                         // 9 places
    string saveAll() { users.save(); rides.save(); return ""; }   // "" means no error
    void addDefaultUsers() {                                  // first run only
        users.add(new Passenger(1, "Ali Raza"));      users.add(new Passenger(2, "Sara Khan"));
        users.add(new Driver(3, "Ahmed Ali", 2));     users.add(new Driver(4, "Kashif Raza", 1));   // Car, Rickshaw
        users.add(new AIDriver(5, "Zeeshan Malik", 2, 1.03));
        users.add(new AIDriver(6, "Naveed Iqbal", 2, 1.11));
        users.add(new AIDriver(7, "Usman Tariq", 0, 1.00));
        users.add(new AIDriver(8, "Faisal Butt", 1, 0.95));
        users.add(new AIDriver(9, "Hamza Sheikh", 3, 1.19));
        for (int i = 4; i < 9; i++) users.at(i)->setRating(46, 10);   // AI drivers start at 4.6
        saveAll();
    }
public:
    RideShare() : users("users.txt"), rides("rides.txt") {
        string names[9] = {"Gulberg", "DHA Phase 5", "Johar Town", "Model Town", "Dolmen Mall",
                           "Lake City", "Bahria Town", "University of Lahore", "Faisal Town"};
        double xy[9][2] = {{3, 5}, {10, 2}, {-2, -4}, {0, 0}, {12, 0}, {1, 8}, {-8, -9}, {-1, -12}, {8, -6}};
        for (int i = 0; i < 9; i++) places[i] = Place(names[i], xy[i][0], xy[i][1]);
        users.load();
        rides.load();
        if (users.count() == 0) addDefaultUsers();
    }
    // getters for the GUI
    int placeCount() const { return 9; }
    string placeName(int i) const { return places[i].getName(); }
    Place getPlace(int i) const { return places[i]; }
    double distance(int a, int b) const { return places[a].distanceTo(places[b]); }
    int userCount() const { return users.count(); }
    User* userAt(int i) { return users.at(i); }
    User* findUser(int id) { return users.findById(id); }
    int rideCount() const { return rides.count(); }
    Ride* rideAt(int i) { return rides.at(i); }
    Ride* findRide(int id) { return rides.findById(id); }
    Ride* activeRideOf(int userId) {                          // current ride of passenger or driver
        for (int i = 0; i < rides.count(); i++) {
            Ride* r = rides.at(i);
            bool mine = r->getPassengerId() == userId || r->getDriverId() == userId;
            if (mine && r->isActive()) return r;
        }
        return NULL;
    }
    Ride* lastUnratedRide(int passengerId) {
        Ride* found = NULL;
        for (int i = 0; i < rides.count(); i++) {
            Ride* r = rides.at(i);
            if (r->getPassengerId() == passengerId && r->getStatus() == COMPLETED && r->getRating() == 0) found = r;
        }
        return found;
    }
    // passenger actions
    string requestRide(int passengerId, int from, int to, int vehicle, double fare) {
        if (from < 0 || to < 0) return "Please choose pickup and drop-off.";
        if (from == to) return "Pickup and drop-off cannot be the same.";
        if (vehicle < 0) return "Please choose a vehicle.";
        if (fare <= 0) return "Please enter your offer in Rs.";
        if (activeRideOf(passengerId) != NULL) return "You already have an active ride.";
        Ride* r = new Ride(rides.nextId(), passengerId, from, to, vehicle, distance(from, to), fare);
        rides.add(r);
        aiDriversSendOffers(r);
        return saveAll();
    }
    string acceptOffer(int passengerId, int rideId, int driverId) {
        Ride* r = findRide(rideId);
        if (r == NULL || r->getPassengerId() != passengerId || r->getStatus() != OPEN) return "This ride is not open.";
        Offer* o = r->findOffer(driverId);
        if (o == NULL) return "Please select an offer first.";
        if (activeRideOf(driverId) != NULL) return "This driver is busy with another ride.";
        r->accept(driverId, o->getPrice());
        return saveAll();
    }
    string cancelRide(int passengerId, int rideId) {
        Ride* r = findRide(rideId);
        if (r == NULL || r->getPassengerId() != passengerId) return "Ride not found.";
        if (r->getStatus() != OPEN && r->getStatus() != ACCEPTED) return "The trip has started, it cannot be cancelled.";
        r->cancel();
        return saveAll();
    }
    string rateRide(int passengerId, int rideId, int stars) {
        Ride* r = findRide(rideId);
        if (stars < 1 || stars > 5) return "Rating must be 1 to 5 stars.";
        if (r == NULL || r->getPassengerId() != passengerId || r->getStatus() != COMPLETED) return "Only a completed ride can be rated.";
        if (r->getRating() != 0) return "This ride is already rated.";
        r->rate(stars);
        findUser(r->getDriverId())->addRating(stars);
        return saveAll();
    }
    
	// driver actions
    string sendOffer(int driverId, int rideId, double price) {
        User* d = findUser(driverId);
        Ride* r = findRide(rideId);
        if (r == NULL || r->getStatus() != OPEN) return "Please select an open request.";
        if (d->getVehicle() != r->getVehicle()) return "This request needs a different vehicle.";
        if (activeRideOf(driverId) != NULL) return "Finish your current ride first.";
        if (price <= 0) return "Please enter your price in Rs.";
        r->addOffer(driverId, price);
        return saveAll();
    }
    string startRide(int driverId) {
        Ride* r = activeRideOf(driverId);
        if (r == NULL || r->getDriverId() != driverId || r->getStatus() != ACCEPTED) return "You can only start an ACCEPTED ride.";
        r->start();
        return saveAll();
    }
    string completeRide(int driverId) {
        Ride* r = activeRideOf(driverId);
        if (r == NULL || r->getDriverId() != driverId || r->getStatus() != ONGOING) return "You can only complete an ONGOING ride.";
        r->complete();
        return saveAll();
    }
    // AI drivers
    // every free AI driver with the same vehicle sends an offer (polymorphism)
    void aiDriversSendOffers(Ride* r) {
        double suggested = Fare::suggest(r->getVehicle(), r->getKm());
        for (int i = 0; i < users.count(); i++) {
            User* u = users.at(i);
            if (u->isAI() && u->getVehicle() == r->getVehicle() && activeRideOf(u->getId()) == NULL)
                r->addOffer(u->getId(), u->decidePrice(suggested, r->getOfferedFare()));
        }
    }
    // moves AI rides one step (start / complete), returns true if something changed
    bool aiTick() {
        bool changed = false;
        for (int i = 0; i < rides.count(); i++) {
            Ride* r = rides.at(i);
            User* d = findUser(r->getDriverId());
            if (d == NULL || !d->isAI()) continue;
            if (r->getStatus() == ACCEPTED)     { r->start();    changed = true; }
            else if (r->getStatus() == ONGOING) { r->complete(); changed = true; }
        }
        if (changed) saveAll();
        return changed;
    }
};

// ---------------- PART 5: GUI (Win32) ----------------
// colours
const COLORREF NAVY = RGB(1, 7, 54), NAVY2 = RGB(13, 28, 66), BLUE = RGB(34, 57, 111), CREAM = RGB(252, 241, 208),
               BG = RGB(253, 249, 238), WHITE = RGB(255, 255, 255), SOFT = RGB(250, 246, 234), GREY = RGB(90, 96, 117),
               GREEN = RGB(46, 125, 91), RED = RGB(192, 57, 43), ORANGE = RGB(196, 120, 20), ROAD = RGB(240, 224, 182);
// control ids
enum { ID_USER = 100, ID_FROM, ID_TO, ID_FARE, ID_REQUEST, ID_OFFERS, ID_ACCEPT, ID_CANCEL, ID_STARS, ID_RATE,
       ID_REQUESTS, ID_PRICE, ID_SEND, ID_START, ID_COMPLETE, ID_HISTORY, ID_TIMER, ID_HEADING, ID_VEHICLE };
RideShare app;                     // the whole system
User* current = NULL;              // selected user
int vehicle = 2;                   // selected vehicle (2 = Car)
HWND window, userButton, panelTitle, statusLabel, messageLabel, historyList, suggestLabel, acceptButton;
HWND fromBox, toBox, fareBox, offersList, starsBox, requestsList, priceBox;
HWND passengerPanel[30], driverPanel[15];     // hidden or shown by role
int passengerCount = 0, driverCount = 0;
int offerIds[10], requestIds[500];            // ride / driver id of each row
struct Row { string title, sub, right; COLORREF colour; };   // data of one list row
Row offerRows[10], requestRows[500], historyRows[500];
HBRUSH bgBrush, whiteBrush, softBrush, navyBrush, blueBrush, creamBrush, greenBrush, redBrush, orangeBrush, placeBrush;
HPEN roadPen, routePen, noPen;
HFONT normalFont, boldFont, headFont, titleFont, smallFont;
COLORREF messageColour = GREEN;
const RECT MAP = {484, 172, 956, 432};        // map area
double carT = 0;                              // 0 = start, 1 = reached
int animRide = 0, animStatus = -1;            // ride shown by the car

// functions to make controls
HWND make(const char* type, const char* text, DWORD style, int x, int y, int w, int h, int id) {
    HWND h1 = CreateWindowA(type, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, window, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageA(h1, WM_SETFONT, (WPARAM)normalFont, TRUE);
    return h1;
}
HWND label(const char* text, int x, int y, int w) { return make("STATIC", text, 0, x, y, w, 20, 0); }
HWND heading(const char* text, int x, int y, int w) {          // a bold card title
    HWND h1 = make("STATIC", text, 0, x, y, w, 26, ID_HEADING);
    SendMessageA(h1, WM_SETFONT, (WPARAM)headFont, TRUE);
    return h1;
}
HWND button(const char* text, int x, int y, int w, int h, int id) { return make("BUTTON", text, BS_OWNERDRAW, x, y, w, h, id); }
HWND combo(int x, int y, int w, int id) { return make("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL, x, y, w, 250, id); }
HWND list(int x, int y, int w, int h, int id) {               // owner drawn rows
    return make("LISTBOX", "", WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT, x, y, w, h, id);
}
HWND edit(int x, int y, int w, int id) { return make("EDIT", "", ES_NUMBER | ES_CENTER, x, y, w, 24, id); }
string getText(HWND h) { char buf[64]; GetWindowTextA(h, buf, 64); return buf; }
int selected(HWND h, bool isList) { return (int)SendMessageA(h, isList ? LB_GETCURSEL : CB_GETCURSEL, 0, 0); }
void addItem(HWND h, string s, bool isList) { SendMessageA(h, isList ? LB_ADDSTRING : CB_ADDSTRING, 0, (LPARAM)s.c_str()); }
void clearList(HWND h) { SendMessageA(h, LB_RESETCONTENT, 0, 0); }
void showMessage(string error, string success) {           // green or red message
    messageColour = error.empty() ? GREEN : RED;
    SetWindowTextA(messageLabel, (error.empty() ? success : error).c_str());
}
string initials(string name) {                             // "Zeeshan Malik" -> "ZM"
    string s = name.substr(0, 1);
    size_t space = name.find(' ');
    if (space != string::npos) s += name.substr(space + 1, 1);
    return s;
}
// e.g. "Gulberg -> Airport"
string route(Ride* r) { return app.placeName(r->getFrom()) + " -> " + app.placeName(r->getTo()); }
// shows the suggested fare when places or vehicle change
void updateSuggestion() {
    int from = selected(fromBox, false), to = selected(toBox, false);
    if (from < 0 || to < 0 || from == to) { SetWindowTextA(suggestLabel, "Choose pickup and drop-off"); return; }
    double km = app.distance(from, to), fare = roundTo10(Fare::suggest(vehicle, km));
    string rate = "Rs " + toText(Fare::base(vehicle)) + " + " + toText(Fare::perKm(vehicle)) + "/km";
    SetWindowTextA(suggestLabel, (toText(km) + " km  \xB7  " + rate + "  \xB7  Suggested").c_str());
    SetWindowTextA(fareBox, toText(fare).c_str());
    InvalidateRect(window, NULL, FALSE);         // redraw
}

// refresh: fill the lists again from the system
// every list row is a Row, paintRow() draws it
void refreshLists() {
    clearList(offersList); clearList(requestsList); clearList(historyList);
    int offers = 0, requests = 0, history = 0;
    SetWindowTextA(acceptButton, "Accept offer");
    Ride* mine = app.activeRideOf(current->getId());
    if (current->getRole() == "Passenger" && mine != NULL && mine->getStatus() == OPEN) {
        mine->sortOffers();                                      // cheapest first
        for (int i = 0; i < mine->getOfferCount(); i++) {
            Offer o = mine->getOffer(i);
            User* d = app.findUser(o.getDriverId());
            string who = d->isAI() ? "AI driver" : "Driver";
            Row row = {d->getName(), who + "  \xB7  rating " + d->ratingText(), money(o.getPrice()), NAVY};
            offerRows[offers] = row;  offerIds[offers++] = d->getId();
            addItem(offersList, d->getName(), true);
        }
    }
    if (current->getRole() != "Passenger") {                    // drivers see requests for their vehicle
        for (int i = 0; i < app.rideCount(); i++) {
            Ride* r = app.rideAt(i);
            if (r->getStatus() != OPEN || r->getVehicle() != current->getVehicle()) continue;
            Offer* o = r->findOffer(current->getId());
            string sub = route(r) + (o ? "  \xB7  you " + money(o->getPrice()) : "");
            string name = app.findUser(r->getPassengerId())->getName();
            Row row = {name, sub, money(r->getOfferedFare()), NAVY};
            requestRows[requests] = row;  requestIds[requests++] = r->getId();
            addItem(requestsList, name, true);
        }
    }
    for (int i = app.rideCount() - 1; i >= 0; i--) {             // newest first
        Ride* r = app.rideAt(i);
        if (r->getPassengerId() != current->getId() && r->getDriverId() != current->getId()) continue;
        double fare = r->getStatus() == COMPLETED ? r->getFinalFare() : r->getOfferedFare();
        string stars = r->getRating() ? "rated " + toText(r->getRating()) + " / 5 stars" : "";
        if (r->getStatus() == COMPLETED && r->getRating() == 0) stars = "not rated yet";
        COLORREF colour = r->getStatus() == COMPLETED ? GREEN : (r->getStatus() == CANCELLED ? RED : NAVY);
        Row row = {route(r), stars, Ride::statusName(r->getStatus()) + "  \xB7  " + money(fare), colour};
        historyRows[history++] = row;
        addItem(historyList, route(r), true);
    }
}
void refreshStatus() {
    Ride* r = app.activeRideOf(current->getId());
    string text = "No active ride. Choose a trip to see it on the map.";
    if (r != NULL && r->getStatus() == OPEN) text = "Ride #" + toText(r->getId()) + "  \xB7  waiting for offers  \xB7  your offer " + money(r->getOfferedFare());
    else if (r != NULL) {
        bool iAmDriver = r->getDriverId() == current->getId();
        User* other = app.findUser(iAmDriver ? r->getPassengerId() : r->getDriverId());
        text = "Ride #" + toText(r->getId()) + "  \xB7  " + other->getName() + "  \xB7  " + money(r->getFinalFare()) + "  \xB7  " + toText(r->getKm()) + " km";
    } else if (current->getRole() == "Passenger" && app.lastUnratedRide(current->getId()) != NULL)
        text = "Your trip is complete! Rate the driver below.";
    SetWindowTextA(statusLabel, text.c_str());
}
void refresh() {
    if (current == NULL) return;
    bool passenger = current->getRole() == "Passenger";
    SetWindowTextA(userButton, (current->getName() + "  \xB7  " + current->getRole()).c_str());
    SetWindowTextA(panelTitle, passenger ? "Book a ride" : "Ride requests");
    for (int i = 0; i < passengerCount; i++) ShowWindow(passengerPanel[i], passenger ? SW_SHOW : SW_HIDE);
    for (int i = 0; i < driverCount; i++) ShowWindow(driverPanel[i], passenger ? SW_HIDE : SW_SHOW);
    refreshLists();
    refreshStatus();
    InvalidateRect(window, NULL, TRUE);
}

// button actions
void chooseUser() {                                        // menu to switch user
    HMENU menu = CreatePopupMenu();
    for (int i = 0; i < app.userCount(); i++)
        if (!app.userAt(i)->isAI()) AppendMenuA(menu, MF_STRING, i + 1, (app.userAt(i)->getName() + "  (" + app.userAt(i)->getRole() + ")").c_str());
    RECT r;  GetWindowRect(userButton, &r);
    int pick = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN, r.left, r.bottom + 4, 0, window, NULL);
    DestroyMenu(menu);
    if (pick == 0) return;
    current = app.userAt(pick - 1);
    showMessage("", "Hello " + current->getName() + "!");
    refresh();
}
void onButton(int id) {
    int me = current->getId();
    Ride* r = app.activeRideOf(me);
    if (id == ID_REQUEST) {
        int fare = atoi(getText(fareBox).c_str());
        showMessage(app.requestRide(me, selected(fromBox, false), selected(toBox, false), vehicle, fare),
                    "Ride requested. Offers are below, cheapest first.");
    } else if (id == ID_ACCEPT) {
        int row = selected(offersList, true);
        if (r == NULL || row < 0) showMessage("Please select an offer first.", "");
        else showMessage(app.acceptOffer(me, r->getId(), offerIds[row]), "Offer accepted. Your driver is coming.");
    } else if (id == ID_CANCEL) {
        if (r == NULL) showMessage("You have no active ride.", "");
        else showMessage(app.cancelRide(me, r->getId()), "Ride cancelled.");
    } else if (id == ID_RATE) {
        Ride* last = app.lastUnratedRide(me);
        if (last == NULL) showMessage("No completed ride to rate.", "");
        else showMessage(app.rateRide(me, last->getId(), selected(starsBox, false) + 1), "Thank you for the rating!");
    } else if (id == ID_SEND) {
        int row = selected(requestsList, true);
        int price = atoi(getText(priceBox).c_str());
        if (row < 0) showMessage("Please select a request first.", "");
        else showMessage(app.sendOffer(me, requestIds[row], price), "Offer sent to the passenger.");
    } else if (id == ID_START) {
        showMessage(app.startRide(me), "Ride started.");
    } else if (id == ID_COMPLETE) {
        showMessage(app.completeRide(me), "Ride completed. Well done!");
    }
    refresh();
}

// make all controls (only once)
void createControls() {
    userButton = button("", 700, 18, 276, 40, ID_USER);       // in the dark header
    // left card: passenger form or driver requests
    panelTitle = heading("Book a ride", 44, 116, 250);
    passengerPanel[passengerCount++] = label("Pickup", 44, 162, 74);     fromBox = combo(124, 158, 292, ID_FROM);
    passengerPanel[passengerCount++] = label("Drop-off", 44, 202, 74);   toBox = combo(124, 198, 292, ID_TO);
    for (int i = 0; i < app.placeCount(); i++) { addItem(fromBox, app.placeName(i), false); addItem(toBox, app.placeName(i), false); }
    for (int v = 0; v < 4; v++)                                // Bike, Rickshaw, Car, AC Car buttons
        passengerPanel[passengerCount++] = button(Fare::vehicleName(v).c_str(), 44 + v * 94, 240, 88, 36, ID_VEHICLE + v);
    suggestLabel = label("Choose pickup and drop-off", 44, 294, 280);
    fareBox = edit(332, 292, 84, ID_FARE);
    passengerPanel[passengerCount++] = button("Request ride", 44, 328, 372, 42, ID_REQUEST);
    passengerPanel[passengerCount++] = label("Offers  \xB7  cheapest first", 44, 386, 300);
    offersList = list(44, 410, 372, 186, ID_OFFERS);
    acceptButton = button("Accept offer", 44, 610, 182, 42, ID_ACCEPT);
    passengerPanel[passengerCount++] = button("Cancel", 234, 610, 182, 42, ID_CANCEL);
    HWND p[] = {fromBox, toBox, fareBox, suggestLabel, offersList, acceptButton};
    for (int i = 0; i < 6; i++) passengerPanel[passengerCount++] = p[i];
    driverPanel[driverCount++] = label("Open requests for your vehicle", 44, 162, 372);
    requestsList = list(44, 186, 372, 212, ID_REQUESTS);
    driverPanel[driverCount++] = label("Your price (Rs)", 44, 424, 110);
    priceBox = edit(160, 420, 90, ID_PRICE);
    driverPanel[driverCount++] = button("Send offer", 262, 412, 154, 40, ID_SEND);
    driverPanel[driverCount++] = label("Your current ride", 44, 478, 200);
    driverPanel[driverCount++] = button("Start ride", 44, 502, 182, 42, ID_START);
    driverPanel[driverCount++] = button("Complete ride", 234, 502, 182, 42, ID_COMPLETE);
    driverPanel[driverCount++] = requestsList;  driverPanel[driverCount++] = priceBox;
    // right side: map card and history card
    heading("Live map", 484, 114, 200);
    statusLabel = label("", 484, 144, 472);
    heading("Trip history", 484, 486, 160);
    starsBox = combo(716, 486, 104, ID_STARS);
    for (int s = 1; s <= 5; s++) addItem(starsBox, toText(s) + (s == 1 ? " star" : " stars"), false);
    SendMessageA(starsBox, CB_SETCURSEL, 4, 0);
    passengerPanel[passengerCount++] = button("Rate driver", 828, 482, 128, 32, ID_RATE);   // only passengers rate
    passengerPanel[passengerCount++] = starsBox;
    historyList = list(484, 526, 472, 130, ID_HISTORY);
    messageLabel = make("STATIC", "", 0, 24, 676, 900, 20, 0);
    SetTimer(window, ID_TIMER, 50, NULL);          // 50 ms timer
    current = app.userAt(0);                       // first passenger
    refresh();
}

// drawing helpers
void roundRect(HDC dc, int l, int t, int r, int b, HBRUSH brush, int corner) {
    SelectObject(dc, brush);  SelectObject(dc, noPen);            // no border
    RoundRect(dc, l, t, r, b, corner, corner);
}
void dot(HDC dc, POINT p, int radius, HBRUSH brush) {
    SelectObject(dc, brush);  SelectObject(dc, noPen);
    Ellipse(dc, p.x - radius, p.y - radius, p.x + radius + 1, p.y + radius + 1);
}
void write(HDC dc, string text, RECT r, COLORREF colour, HFONT font, UINT align) {
    SetBkMode(dc, TRANSPARENT);  SetTextColor(dc, colour);  SelectObject(dc, font);
    DrawTextA(dc, text.c_str(), -1, &r, align | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}
// small rounded label, used for the status
void pill(HDC dc, string text, int right, int top, HBRUSH brush, COLORREF textColour) {
    int width = (int)text.size() * 9 + 24;
    roundRect(dc, right - width, top, right, top + 24, brush, 24);
    RECT r = {right - width, top, right, top + 24};
    write(dc, text, r, textColour, smallFont, DT_CENTER);
}
// ---- mini map ----
// map is 24 x 24 km, change km to pixels
POINT toPixel(double x, double y) {
    POINT p = {MAP.left + 14 + (LONG)((x + 10) * (MAP.right - MAP.left - 28) / 24),
               MAP.bottom - 14 - (LONG)((y + 14) * (MAP.bottom - MAP.top - 28) / 24)};
    return p;
}
POINT placePixel(int i) { return toPixel(app.getPlace(i).getX(), app.getPlace(i).getY()); }
void mapLabel(HDC dc, POINT p, string text) {
    RECT r = {p.x + 12, p.y - 9, p.x + 170, p.y + 9};
    write(dc, text, r, NAVY, smallFont, DT_LEFT);
}
void drawMap(HDC dc) {
    roundRect(dc, MAP.left, MAP.top, MAP.right, MAP.bottom, creamBrush, 22);
    SelectObject(dc, roadPen);                                  // roads
    for (int k = -8; k <= 12; k += 4) {
        POINT a = toPixel(k, -14), b = toPixel(k, 10), c = toPixel(-10, k - 2), d = toPixel(14, k - 2);
        MoveToEx(dc, a.x, a.y, NULL);  LineTo(dc, b.x, b.y);
        MoveToEx(dc, c.x, c.y, NULL);  LineTo(dc, d.x, d.y);
    }
    for (int i = 0; i < app.placeCount(); i++) dot(dc, placePixel(i), 4, placeBrush);
    // show the active ride, or the places chosen in the form
    Ride* r = current ? app.activeRideOf(current->getId()) : NULL;
    int from = -1, to = -1;
    if (r != NULL) { from = r->getFrom(); to = r->getTo(); }
    else if (current != NULL && current->getRole() == "Passenger") { from = selected(fromBox, false); to = selected(toBox, false); }
    if (from < 0 || to < 0 || from == to) return;
    POINT a = placePixel(from), b = placePixel(to);
    SelectObject(dc, routePen);
    MoveToEx(dc, a.x, a.y, NULL);  LineTo(dc, b.x, b.y);
    dot(dc, a, 8, blueBrush);    mapLabel(dc, a, app.placeName(from));     // pickup = blue
    dot(dc, b, 8, navyBrush);    mapLabel(dc, b, app.placeName(to));       // drop-off = navy
    if (r == NULL || r->getStatus() == OPEN) return;
    // ACCEPTED: car comes to pickup. ONGOING: car goes to drop-off
    POINT start = a, end = b;
    if (r->getStatus() == ACCEPTED) { start = toPixel(app.getPlace(from).getX() - 3, app.getPlace(from).getY() + 3); end = a; }
    POINT car = {start.x + (LONG)((end.x - start.x) * carT), start.y + (LONG)((end.y - start.y) * carT)};
    dot(dc, car, 12, navyBrush);
    dot(dc, car, 5, creamBrush);
}
// moves the car a little (timer)
void moveCar() {
    Ride* r = current ? app.activeRideOf(current->getId()) : NULL;
    if (r == NULL || r->getStatus() == OPEN) { carT = 1; return; }     // no car to move
    if (r->getId() != animRide || r->getStatus() != animStatus) {   // new ride or new status
        animRide = r->getId();  animStatus = r->getStatus();  carT = 0;
    }
    carT = min(1.0, carT + 0.05 / 3);                       // 3 seconds
    InvalidateRect(window, &MAP, FALSE);
}
// draws the window: header and the three cards
void paintWindow(HDC dc) {
    RECT r;  GetClientRect(window, &r);
    FillRect(dc, &r, bgBrush);
    RECT header = {0, 0, r.right, 76};
    FillRect(dc, &header, navyBrush);
    POINT logo = {44, 38};
    dot(dc, logo, 17, creamBrush);  dot(dc, logo, 6, navyBrush);     // logo
    RECT title = {72, 10, 400, 46}, sub = {73, 44, 400, 66}, signedIn = {560, 18, 690, 58};
    write(dc, "RideShare", title, CREAM, titleFont, DT_LEFT);
    write(dc, "Your price. Your ride.", sub, RGB(176, 186, 214), normalFont, DT_LEFT);
    write(dc, "Signed in as", signedIn, RGB(176, 186, 214), normalFont, DT_RIGHT);
    roundRect(dc, 20, 96, 440, 668, whiteBrush, 26);         // left card
    roundRect(dc, 460, 96, 980, 452, whiteBrush, 26);        // live map card
    roundRect(dc, 460, 468, 980, 668, whiteBrush, 26);       // history card
    if (current == NULL) return;
    string chip = current->getRole();                        // role chip on the left card
    if (current->getVehicle() >= 0) chip = Fare::vehicleName(current->getVehicle()) + "  \xB7  " + current->ratingText();
    pill(dc, chip, 416, 118, creamBrush, BLUE);
    Ride* ride = app.activeRideOf(current->getId());         // status chip on the map card
    HBRUSH colours[3] = {orangeBrush, blueBrush, greenBrush};
    if (ride != NULL) pill(dc, Ride::statusName(ride->getStatus()), 956, 116, colours[ride->getStatus()], WHITE);
    else pill(dc, "NO RIDE", 956, 116, softBrush, GREY);
    drawMap(dc);
}
// draws our own buttons
void paintButton(DRAWITEMSTRUCT* d) {
    int id = d->CtlID;
    RECT box = d->rcItem;
    char text[60];
    GetWindowTextA(d->hwndItem, text, 60);
    FillRect(d->hDC, &box, id == ID_USER ? navyBrush : whiteBrush);   // background
    HBRUSH fill = blueBrush;
    COLORREF ink = CREAM;
    if (id == ID_ACCEPT || id == ID_START || id == ID_COMPLETE) { fill = greenBrush; ink = WHITE; }
    if (id >= ID_VEHICLE && id != ID_VEHICLE + vehicle) { fill = softBrush; ink = NAVY2; }
    if (id == ID_USER) { fill = creamBrush; ink = NAVY; }
    if (d->itemState & ODS_SELECTED) { fill = navyBrush; ink = CREAM; }     // pressed
    int corner = id >= ID_VEHICLE ? 12 : box.bottom - box.top;
    roundRect(d->hDC, box.left, box.top, box.right, box.bottom, fill, corner);
    if (id == ID_CANCEL && !(d->itemState & ODS_SELECTED)) {            // red border
        roundRect(d->hDC, box.left, box.top, box.right, box.bottom, redBrush, corner);
        roundRect(d->hDC, box.left + 2, box.top + 2, box.right - 2, box.bottom - 2, whiteBrush, corner - 4);
        ink = RED;
    }
    if (id == ID_USER && current != NULL) {                  // initials circle
        POINT c = {box.left + 22, (box.top + box.bottom) / 2};
        dot(d->hDC, c, 14, blueBrush);
        RECT ir = {c.x - 14, c.y - 14, c.x + 14, c.y + 14};
        write(d->hDC, initials(current->getName()), ir, CREAM, smallFont, DT_CENTER);
        box.left += 30;
    }
    write(d->hDC, text, box, ink, boldFont, DT_CENTER);
}
// draws one row of a list
void paintRow(DRAWITEMSTRUCT* d) {
    if (d->itemID == (UINT)-1) return;
    Row row = offerRows[0];                                  // which list, which row?
    if (d->CtlID == ID_OFFERS) row = offerRows[d->itemID];
    if (d->CtlID == ID_REQUESTS) row = requestRows[d->itemID];
    if (d->CtlID == ID_HISTORY) row = historyRows[d->itemID];
    RECT r = d->rcItem;
    FillRect(d->hDC, &r, whiteBrush);
    bool chosen = (d->itemState & ODS_SELECTED) != 0;
    if (chosen) roundRect(d->hDC, r.left, r.top + 3, r.right - 2, r.bottom - 3, blueBrush, 14);   // blue outline
    roundRect(d->hDC, r.left + 2, r.top + 5, r.right - 4, r.bottom - 5, chosen ? whiteBrush : softBrush, 12);
    RECT rightBox = {r.right - 180, r.top, r.right - 14, r.bottom};
    if (d->CtlID == ID_HISTORY) {                            // history row
        RECT left = {r.left + 14, r.top + 6, r.right - 180, r.top + 28}, below = {r.left + 14, r.top + 26, r.right - 180, r.bottom - 6};
        write(d->hDC, row.title, left, NAVY2, normalFont, DT_LEFT);
        write(d->hDC, row.sub, below, GREY, smallFont, DT_LEFT);
        write(d->hDC, row.right, rightBox, row.colour, smallFont, DT_RIGHT);
        return;
    }
    POINT c = {r.left + 30, (r.top + r.bottom) / 2};         // initials circle
    dot(d->hDC, c, 16, creamBrush);
    RECT ir = {c.x - 16, c.y - 16, c.x + 16, c.y + 16}, name = {r.left + 56, r.top + 8, r.right - 90, r.top + 30};
    RECT sub = {r.left + 56, r.top + 28, r.right - 90, r.bottom - 8}, price = {r.right - 110, r.top, r.right - 16, r.bottom};
    write(d->hDC, initials(row.title), ir, BLUE, smallFont, DT_CENTER);
    write(d->hDC, row.title, name, NAVY, boldFont, DT_LEFT);
    write(d->hDC, row.sub, sub, GREY, smallFont, DT_LEFT);
    write(d->hDC, row.right, price, row.colour, headFont, DT_RIGHT);
}

// window procedure, all events come here
LRESULT CALLBACK WindowProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        window = h;  createControls();
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        paintWindow(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MEASUREITEM:                                     // row height
        ((MEASUREITEMSTRUCT*)lp)->itemHeight = ((MEASUREITEMSTRUCT*)lp)->CtlID == ID_HISTORY ? 52 : 60;
        return TRUE;
    case WM_DRAWITEM:
        if (((DRAWITEMSTRUCT*)lp)->CtlType == ODT_LISTBOX) paintRow((DRAWITEMSTRUCT*)lp);
        else paintButton((DRAWITEMSTRUCT*)lp);
        return TRUE;
    case WM_CTLCOLORSTATIC: {                                // label colours
        HDC dc = (HDC)wp;
        HWND control = (HWND)lp;
        SetBkMode(dc, TRANSPARENT);
        COLORREF colour = NAVY2;
        if (control == messageLabel) colour = messageColour;
        if (control == suggestLabel || control == statusLabel) colour = GREY;
        if (GetDlgCtrlID(control) == ID_HEADING) colour = NAVY;
        SetTextColor(dc, colour);
        return (LRESULT)(control == messageLabel ? bgBrush : whiteBrush);
    }
    case WM_CTLCOLORLISTBOX:                                 // soft cream boxes
    case WM_CTLCOLOREDIT:
        SetBkMode((HDC)wp, TRANSPARENT);
        SetTextColor((HDC)wp, NAVY);
        if ((HWND)lp == offersList || (HWND)lp == requestsList || (HWND)lp == historyList) return (LRESULT)whiteBrush;
        return (LRESULT)softBrush;
    case WM_COMMAND: {
        int id = LOWORD(wp), note = HIWORD(wp);
        if (id == ID_USER) chooseUser();
        else if (id >= ID_VEHICLE) { vehicle = id - ID_VEHICLE; updateSuggestion(); }
        else if ((id == ID_FROM || id == ID_TO) && note == CBN_SELCHANGE) updateSuggestion();
        else if (id == ID_OFFERS && note == LBN_SELCHANGE) {          // show price on Accept
            Ride* r = app.activeRideOf(current->getId());
            Offer* o = r ? r->findOffer(offerIds[selected(offersList, true)]) : NULL;
            if (o) SetWindowTextA(acceptButton, ("Accept " + money(o->getPrice())).c_str());
        } else if (id >= ID_REQUEST && id <= ID_COMPLETE && note == BN_CLICKED && current != NULL) onButton(id);
        return 0;
    }
    case WM_TIMER:
        moveCar();
        if (carT >= 1 && app.aiTick()) refresh();           // AI acts when the car arrives
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show) {
    FreeConsole();                                           // no console window
    bgBrush = CreateSolidBrush(BG);         whiteBrush = CreateSolidBrush(WHITE);   softBrush = CreateSolidBrush(SOFT);
    navyBrush = CreateSolidBrush(NAVY);     blueBrush = CreateSolidBrush(BLUE);     creamBrush = CreateSolidBrush(CREAM);
    greenBrush = CreateSolidBrush(GREEN);   redBrush = CreateSolidBrush(RED);       orangeBrush = CreateSolidBrush(ORANGE);
    placeBrush = CreateSolidBrush(RGB(184, 169, 130));
    roadPen = CreatePen(PS_SOLID, 6, ROAD);   routePen = CreatePen(PS_SOLID, 4, BLUE);
    noPen = (HPEN)GetStockObject(NULL_PEN);
    normalFont = CreateFontA(-15, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 5, 0, "Segoe UI");
    boldFont   = CreateFontA(-15, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 5, 0, "Segoe UI");
    headFont   = CreateFontA(-19, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 5, 0, "Segoe UI");
    titleFont  = CreateFontA(-30, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 5, 0, "Segoe UI");
    smallFont  = CreateFontA(-12, 0, 0, 0, 600, 0, 0, 0, 0, 0, 0, 5, 0, "Segoe UI");
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = WindowProc;                 wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);    wc.lpszClassName = "RideShareWindow";
    RegisterClassA(&wc);
    RECT size = {0, 0, 1000, 700};                            // window size
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&size, style, FALSE);
    CreateWindowA("RideShareWindow", "RideShare", style, 80, 20, size.right - size.left, size.bottom - size.top,
                  NULL, NULL, inst, NULL);
    ShowWindow(window, show);
    MSG m;
    while (GetMessageA(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageA(&m); }
    return 0;
}
