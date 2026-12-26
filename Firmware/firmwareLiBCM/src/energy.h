//Copyright 2021-2024(c) John Sullivan
//github.com/doppelhub/Honda_Insight_LiBCM

#ifndef wattHours_h
    #define wattHours_h

	#define NUM_BYTES_PER_Wh_RECORD 8
	#define NUM_Wh_RECORDS          128
	#define NUM_BYTES_Wh_HISTORY    (NUM_BYTES_PER_Wh_RECORD * NUM_Wh_RECORDS)

	#define MIN_Wh_TO_STORE_TRIP 10

	#define MIN_DECIAMPS_TO_ESTIMATE_RANGE 29 //29=2.9 amps

	uint16_t energy_getAssist_Wh(void);
	uint16_t energy_getRegen_Wh (void);
	
	uint16_t energy_minutesToEmpty(void);
	uint16_t energy_minutesToFull(void);

	void energy_zeroWh(void);
	void energy_storeTrip(void);

	void energy_handler(void);

#endif
