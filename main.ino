#include <EEPROM.h>



#define ANALOG_READ_TIMES 30
#define PIN_PAIR_COUNT 3
#define PIN_DIGITAL_DVD 7
#define PIN_DIGITAL_DOOR 8


#define EEPROM_ADDRESS_DISTANCE 0
#define EEPROM_VALUE_MIN_DISTANCE 1
#define EEPROM_VALUE_MAX_DISTANCE 200

#define SERIAL_PRINTFLN(fmt, ...) do { \
	char buffer[128]; \
	snprintf(buffer, sizeof(buffer), fmt, ##__VA_ARGS__); \
	Serial.println(buffer); \
} while (0)



template <int N>
class PinPair
{
	public:
		PinPair(int potentiometerPin, int ledPin)
			: _potentiometerPin(potentiometerPin) , _ledPin(ledPin)
		{

		}

		int readPotentiometer() const
		{
			_lastPotentiometerVal = _readPin(_potentiometerPin);
			return _lastPotentiometerVal;
		}

		int readLed() const
		{
			//разряжаем кондер от накопленных помех при не вставленном штекере
			pinMode(_ledPin, OUTPUT);
			digitalWrite(_ledPin, LOW);
			delay(5);
			pinMode(_ledPin, INPUT);
			delay(5);

			_lastLedVal = _readPin(_ledPin);
			return _lastLedVal;
		}

		bool isInRange() const
		{
			const int delta = abs(readPotentiometer() - readLed());
			return delta <= _maxDistance;
		}

		void setMaxDistance(unsigned int distance)
		{
			_maxDistance = distance;
		}

		unsigned int getMaxDistance() const
		{
			return _maxDistance;
		}

		int getLastPotentiometerVal() const
		{
			return _lastPotentiometerVal;
		}

		int getLastLedVal() const
		{
			return _lastLedVal;
		}
	
	private:
		const int _potentiometerPin;
		const int _ledPin;

		mutable int _lastPotentiometerVal = 0;
		mutable int _lastLedVal = 0;

		int _maxDistance = 10;



		int _readPin(int pin) const
		{
			long int sum = 0;
			for(int i = 0; i < N; i++){
				sum += analogRead(pin);
				delay(1);
			}

			return sum / N;
		}
};



const int digitalPinIndicatorArray[PIN_PAIR_COUNT] = {4, 3, 2};

PinPair<ANALOG_READ_TIMES> redPair(A3, A0);
PinPair<ANALOG_READ_TIMES> greenPair(A4, A1);
PinPair<ANALOG_READ_TIMES> bluePair(A5, A2);
PinPair<ANALOG_READ_TIMES>* pairArray[PIN_PAIR_COUNT] = {&redPair, &greenPair, &bluePair};

int distanceValue = 0;

bool doorIsOpen = false;



static void changeState(bool newState)
{
	if(doorIsOpen != newState){
		SERIAL_PRINTFLN("Changing door to: %d", !doorIsOpen);
		
		doorIsOpen = newState;
		digitalWrite(PIN_DIGITAL_DOOR, !doorIsOpen);

		//запускаем проигрывание двд при помощи импульса,
		// удерживать нельзя ибо двд просто зависнет в ожидании команды 
		SERIAL_PRINTFLN("Toggling DVD");

		digitalWrite(PIN_DIGITAL_DVD, HIGH);
		delay(50);
		digitalWrite(PIN_DIGITAL_DVD, LOW);
	}
}


static void handlePairs()
{
	bool all = true;

	for(int i = 0; i < PIN_PAIR_COUNT; i++){

		const bool isInRange = pairArray[i]->isInRange();
		if(isInRange){
			digitalWrite(digitalPinIndicatorArray[i], HIGH);
		}else{
			digitalWrite(digitalPinIndicatorArray[i], LOW);
		}

		SERIAL_PRINTFLN("Pair %d: Expected: %d, Read: %d, Dist: %d", i, pairArray[i]->getLastPotentiometerVal(), pairArray[i]->getLastLedVal(), pairArray[i]->getMaxDistance());

		all &= isInRange;
	}

	changeState(all);

	Serial.write(all ? "All setup\r\n" : "Not all\r\n");
}

static void changeDistanceValue(int val)
{
	distanceValue = val;

	for(int i = 0; i < PIN_PAIR_COUNT; i++){
		pairArray[i]->setMaxDistance(distanceValue);
	}
}

static void initializeValue() {
	int eepromValue = EEPROM.read(EEPROM_ADDRESS_DISTANCE);
	
	if (eepromValue >= EEPROM_VALUE_MIN_DISTANCE && eepromValue <= EEPROM_VALUE_MAX_DISTANCE) {
		changeDistanceValue(eepromValue);
		SERIAL_PRINTFLN("Loaded valid distance value from EEPROM: %d", distanceValue);
	} else {
		changeDistanceValue(15);
		EEPROM.write(EEPROM_ADDRESS_DISTANCE, distanceValue);
		SERIAL_PRINTFLN("Invalid EEPROM distance value detected. Set to default: %d", distanceValue);
	}

}

static void handleSerialCommand()
{
	String command = Serial.readStringUntil('\n');
	command.trim();

	if (command.length() > 0) {
		command.toUpperCase();
		
		if (command.startsWith("SET ")) {
		String valueStr = command.substring(4);
		valueStr.trim();
		
		int newValue = valueStr.toInt();
		
		if (newValue >= EEPROM_VALUE_MIN_DISTANCE && newValue <= EEPROM_VALUE_MAX_DISTANCE) {
			changeDistanceValue(newValue);
			EEPROM.write(EEPROM_ADDRESS_DISTANCE, distanceValue);
			SERIAL_PRINTFLN("Value set to: %d", distanceValue);
		} else {
			SERIAL_PRINTFLN("Error: Value must be between %d and %d", EEPROM_VALUE_MIN_DISTANCE, EEPROM_VALUE_MAX_DISTANCE);
		}
		
		} else if (command.equals("GET")) {
		SERIAL_PRINTFLN("Current distance value: %d", distanceValue);
		
		} else {
		SERIAL_PRINTFLN("Unknown command. Available: SET, GET, RESET");
		}
	}
}



void setup() {
	Serial.begin(9600);

	for(int i = 0; i < PIN_PAIR_COUNT; i++){
		pinMode(digitalPinIndicatorArray[i], OUTPUT);
		digitalWrite(digitalPinIndicatorArray[i], LOW);
	}

	pinMode(PIN_DIGITAL_DVD, OUTPUT);
	digitalWrite(PIN_DIGITAL_DVD, LOW);

	pinMode(PIN_DIGITAL_DOOR, OUTPUT);
	digitalWrite(PIN_DIGITAL_DOOR, HIGH);

	initializeValue();

	SERIAL_PRINTFLN("GameOfMind safe v1.0");
	SERIAL_PRINTFLN("Docs and instructions: https://github.com/keksovmen/GameOfMindCipher");
	SERIAL_PRINTFLN("Commands:");
	SERIAL_PRINTFLN("  SET <value> - Set distance value (%d-%d)", EEPROM_VALUE_MIN_DISTANCE, EEPROM_VALUE_MAX_DISTANCE);
	SERIAL_PRINTFLN("  GET - Get current value");
	SERIAL_PRINTFLN("\r\n");
}

void loop() {
	handlePairs();
	handleSerialCommand();
}