//Copyright 2021-2024(c) John Sullivan
//github.com/doppelhub/Honda_Insight_LiBCM

//maintains battery assist and regen watt hour counts

#include "libcm.h"

uint16_t wattHours_assist = 0;
uint16_t wattHours_regen = 0;

/////////////////////////////////////////////////////////////////////////////////////////

uint16_t energy_getAssist_Wh(void) { return wattHours_assist; }
uint16_t energy_getRegen_Wh (void) { return wattHours_regen;  }

/////////////////////////////////////////////////////////////////////////////////////////

int32_t energySinceLastCall_uWh(void)
{
	static uint32_t timestamp_lastCall_ms = 0;

	uint32_t milliseconds_now = millis();
	uint8_t period_ms = (uint8_t)(milliseconds_now - timestamp_lastCall_ms);
	timestamp_lastCall_ms = milliseconds_now;
	
	if (period_ms > (time_loopPeriod_ms_get() << 2)) { return 0; } //ignore keyOn

	int32_t power_deciWatts = (int32_t)adc_getLatestBatteryCurrent_deciAmps() * LTC68042result_packVoltage_get();

	int32_t uWh_sinceLastUpdate = (power_deciWatts * period_ms * 114) >> 12; //divide by 36

	return uWh_sinceLastUpdate;
}

/////////////////////////////////////////////////////////////////////////////////////////

void energy_zeroWh(void)
{
	wattHours_assist = 0;
	wattHours_regen  = 0;
}

/////////////////////////////////////////////////////////////////////////////////////////

void energy_storeTrip(void)
{
	uint16_t distance_TBD = 0; //JTS2doLater: Add distance //requires SPI link to LiControl

	if ((wattHours_regen  > MIN_Wh_TO_STORE_TRIP) ||
		(wattHours_assist > MIN_Wh_TO_STORE_TRIP)  )
	{
		eeprom_wattHourHistory_storeSession(time_sinceLatestKeyOn_seconds(),
											distance_TBD,
											wattHours_assist,
											wattHours_regen               );
	}

	energy_zeroWh();
}

/////////////////////////////////////////////////////////////////////////////////////////

void accumulate_uWh_to_Wh(void)
{
	static uint32_t uWh_remainder_assist = 0;
	static uint32_t uWh_remainder_regen  = 0;
	int32_t uWh_thisLoop = energySinceLastCall_uWh();

	if (uWh_thisLoop < 0)
	{
		//regen
		uint32_t uWh_helper = uWh_remainder_regen - uWh_thisLoop; //adding, uWh_thisLoop is negative

		while (uWh_helper >= 1000000)
		{
			uWh_helper -= 1000000;
			if (wattHours_regen < 0xFFFF) { wattHours_regen++; }
		}
		uWh_remainder_regen = uWh_helper;
	}
	else
	{
		//assist
		uint32_t uWh_helper = uWh_remainder_assist + uWh_thisLoop;

		while (uWh_helper >= 1000000)
		{
			uWh_helper -= 1000000;
			if (wattHours_assist < 0xFFFF) { wattHours_assist++; }
		}
		uWh_remainder_assist = uWh_helper;
	}
}

/////////////////////////////////////////////////////////////////////////////////////////

uint16_t energy_minutesToEmpty(void)
{
	uint16_t reserve_mAh = (STACK_mAh_NOM>>3); //~0:13% SoC 

	if (adc_getLatestBatteryCurrent_deciAmps() < MIN_DECIAMPS_TO_ESTIMATE_RANGE) { return 9999; } //idle or regen
	else if (SoC_getBatteryStateNow_mAh() < reserve_mAh)  { return   0; } //pack is empty
	else //pack is discharging
	{
		uint16_t usable_mAh = SoC_getBatteryStateNow_mAh() - reserve_mAh;
		uint32_t usable_mAminutes = (uint32_t)usable_mAh * 60;

		uint16_t packCurrentMagnitude_deciAmps = adc_getLatestBatteryCurrent_deciAmps();
		uint32_t packCurrent_mA = (uint32_t)packCurrentMagnitude_deciAmps * 100;
		
		uint16_t timeLeft_minutes = usable_mAminutes / packCurrent_mA;
		return timeLeft_minutes;
	}
}

/////////////////////////////////////////////////////////////////////////////////////////

uint16_t energy_minutesToFull(void)
{
	uint16_t reserve_mAh = STACK_mAh_NOM - (STACK_mAh_NOM>>3); //~87:100% SoC

	if (adc_getLatestBatteryCurrent_deciAmps() > -MIN_DECIAMPS_TO_ESTIMATE_RANGE) { return 9999; } //idle or assist
	else if (SoC_getBatteryStateNow_mAh() > reserve_mAh) { return 0; } //pack is full
	else //pack is charging
	{
		uint16_t usable_mAh = reserve_mAh - SoC_getBatteryStateNow_mAh();
		uint32_t usable_mAminutes = (uint32_t)usable_mAh * 60;

		uint16_t packCurrentMagnitude_deciAmps = -1 * adc_getLatestBatteryCurrent_deciAmps();
		uint32_t packCurrent_mA = (uint32_t)packCurrentMagnitude_deciAmps * 100;

		uint16_t timeLeft_minutes = usable_mAminutes / packCurrent_mA;
		return timeLeft_minutes;
	}
}

/////////////////////////////////////////////////////////////////////////////////////////

void energy_handler(void)
{
	if (key_getSampledState() == KEYSTATE_ON) { accumulate_uWh_to_Wh(); }
}

/////////////////////////////////////////////////////////////////////////////////////////

//JTS2doLater: Add integrator to limit assist/regen energy through motor over any given period
	// Pseudocode that runs every second:
	// static uint32_t energyConsumedPastTenMinutes_J = 0;
	// const uint16_t ENERGY_SUBTRACTED_PER_LOOP_J = 12345; //JTS2doLater: final value TBD
	// const uint32_t MAX_ALLOWED_ENERGY_PER_TEN_MINUTES 10E6 //JTS2doLater: final value TBD
	// const uint32_t MAX_ALLOWED_ENERGY_HYSTERESIS_J  100E3 //JTS2doLater: final value TBD

	// energyConsumedPastTenMinutes_J += packVoltageNow_volts() * packCurrentNow_amps();

	// if (energyConsumedPastTenMinutes_J > ENERGY_SUBTRACTED_PER_LOOP_J) { energyConsumedPastTenMinutes_J -= ENERGY_SUBTRACTED_PER_LOOP; }

	// if (energyConsumedPastTenMinutes_J > MAX_ALLOWED_ENERGY_PER_TEN_MINUTES) { LiControl_limitAssist_kW(8000); }
	// else if (energyConsumedPastTenMinutes_J - MAX_ALLOWED_ENERGY_HYSTERESIS_J < MAX_ALLOWED_ENERGY_PER_TEN_MINUTES) { LiControl_allowFullAssist(); }