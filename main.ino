#include <EEPROM.h>



#define ANALOG_READ_TIMES 30
#define PIN_PAIR_COUNT 3
#define PIN_DIGITAL_DVD 7
#define PIN_DIGITAL_DOOR 8


#define EEPROM_ADDRESS_DISTANCE 0
#define EEPROM_VALUE_MIN_DISTANCE 1
#define EEPROM_VALUE_MAX_DISTANCE 200
#define EEPROM_VALUE_DEFAULT_DISTANCE 8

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
			//pinMode(_ledPin, OUTPUT);
			//digitalWrite(_ledPin, LOW);
			//delay(5);
			//pinMode(_ledPin, INPUT);
			//delay(5);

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

		// в теории запускает двд, но после того как он запущен в первый раз
		// надо отправлять единичный импульс для паузы и плея
		digitalWrite(PIN_DIGITAL_DVD, HIGH);
		delay(200);
		digitalWrite(PIN_DIGITAL_DVD, LOW);
		delay(200);
		digitalWrite(PIN_DIGITAL_DVD, HIGH);
		delay(200);
		digitalWrite(PIN_DIGITAL_DVD, LOW);
	}
}

static void changeDistanceValue(int pairId, int val)
{
	if(pairId == -1){
		for(int i = 0; i < PIN_PAIR_COUNT; i++){
			changeDistanceValue(i, val);
			pairArray[i]->setMaxDistance(val);
		}
	}else{
		pairArray[pairId]->setMaxDistance(val);
		EEPROM.write(EEPROM_ADDRESS_DISTANCE + pairId, val);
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

static void handleSerialCommand()
{
	String command = Serial.readStringUntil('\n');
	command.trim();

	if (command.length() > 0) {
		command.toUpperCase();
		
		if (command.startsWith("SET ")) {
			String valueStr = command.substring(4);
			valueStr.trim();
			int pairId = -1;
			if(valueStr.indexOf(" ") != -1){
				// два параметра
				pairId = valueStr.substring(0, valueStr.indexOf(" ")).toInt();
				valueStr = valueStr.substring(valueStr.indexOf(" "));
				valueStr.trim();
			}
			
			int distanceValue = valueStr.toInt();
			
			if(pairId >= PIN_PAIR_COUNT || pairId < -1){
				SERIAL_PRINTFLN("Invalid Pin id: %d, will use ALL as default", pairId);
				pairId = -1;
			}

			if (distanceValue >= EEPROM_VALUE_MIN_DISTANCE && distanceValue <= EEPROM_VALUE_MAX_DISTANCE) {
				changeDistanceValue(pairId, distanceValue);
				SERIAL_PRINTFLN("Value set to: %d", distanceValue);
			} else {
				SERIAL_PRINTFLN("Error: Value must be between %d and %d", EEPROM_VALUE_MIN_DISTANCE, EEPROM_VALUE_MAX_DISTANCE);
			}
		
		} else {
			SERIAL_PRINTFLN("Unknown command. Available: SET");
		}
	}
}



static void initializeValue() {
	for(int i = 0; i < PIN_PAIR_COUNT; i++){
		int maxDistance = EEPROM.read(EEPROM_ADDRESS_DISTANCE + i);

		if (maxDistance >= EEPROM_VALUE_MIN_DISTANCE && maxDistance <= EEPROM_VALUE_MAX_DISTANCE) {
			changeDistanceValue(i, maxDistance);
			SERIAL_PRINTFLN("Loaded valid distance value for pin: %d, from EEPROM: %d", i, maxDistance);
		} else {
			changeDistanceValue(i, EEPROM_VALUE_DEFAULT_DISTANCE);
			SERIAL_PRINTFLN("Invalid EEPROM distance value detected for pin %d. Set to default: %d", i, EEPROM_VALUE_DEFAULT_DISTANCE);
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
	SERIAL_PRINTFLN("  SET <pinID> <value> - Set distance for specific pin value (%d-%d)", EEPROM_VALUE_MIN_DISTANCE, EEPROM_VALUE_MAX_DISTANCE);
	SERIAL_PRINTFLN("  SET <value> - Set distance for all pins value (%d-%d)", EEPROM_VALUE_MIN_DISTANCE, EEPROM_VALUE_MAX_DISTANCE);
	SERIAL_PRINTFLN("\r\n");
}

void loop() {
	handlePairs();
	handleSerialCommand();
}
