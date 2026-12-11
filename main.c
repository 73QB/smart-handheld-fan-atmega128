#define F_CPU 7372800UL

#include <avr/io.h>
#include <util/delay.h>
#include <stdio.h>
#include <stdarg.h>
#include "myLCD_new.h"

// =====================================================
// STEPPER A4988 (?ã s?a cho 1/16 microstep)
// =====================================================
#define STEP_PIN PB0
#define DIR_PIN  PB1
#define EN_PIN   PB2

#define STEPS_PER_REV 3200    // 200 * 16 vi b??c
#define STEP_DELAY_US 200     // Dùng microsecond thay vì ms (200us HIGH, 200us LOW)
#define SWING_PAUSE_LOOP 20

// =====================================================
// KEYPAD 4x4 DUNG PORTC
// =====================================================
// R1-R4: PC0-PC3
// C1-C4: PC4-PC7
#define KEYPAD_DDR   DDRC
#define KEYPAD_PORT  PORTC
#define KEYPAD_PIN   PINC

#define ROW_MASK 0x0F
#define COL_MASK 0xF0

// =====================================================
// CHE DO QUAT
// =====================================================
#define FAN_MODE_TEMP   0
#define FAN_MODE_FIXED1 1
#define FAN_MODE_FIXED2 2
#define FAN_MODE_FIXED3 3

// =====================================================
// KHAI BAO HAM
// =====================================================
uint16_t read_ADC(unsigned int adc_channel);

void Keypad_Init(void);
char Keypad_RawScan(void);
char Keypad_GetKey(void);

void Handle_Key(char key);
void Update_Fan_PWM(uint16_t nhiet_do);
void LCD_Update(uint16_t nhiet_do);

void Stepper_Init(void);
void Stepper_Enable(void);
void Stepper_Disable(void);
void Stepper_OneStep(uint8_t direction);
void Stepper_Swing_Service(void);
void Stepper_Set_Angle(uint16_t angle_deg);
void Stepper_Bring_Back_Into_Range(void);

// =====================================================
// BIEN TOAN CUC
// =====================================================
uint8_t fan_on = 0;
uint8_t fan_mode = FAN_MODE_TEMP;
uint8_t fan_level = 0;
uint8_t last_fixed_level = 1;

uint8_t swing_on = 0;
uint16_t swing_angle_deg = 180;

int16_t current_pos_steps = 0;
int16_t swing_limit_steps = 50;

uint8_t swing_dir = 1;
uint8_t swing_pausing = 0;
uint8_t swing_pause_count = 0;

uint16_t current_pwm = 0;
uint16_t target_pwm = 0;

char last_key_display = '-';

// =====================================================
// MAIN
// =====================================================
int main(void) {
    _delay_ms(100);

    // ADC
    ADMUX = (1 << REFS0);
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS0);

    // Motor quat thuong: PE2, PE3, PE4/OC3B
    DDRE |= (1 << PE2) | (1 << PE3) | (1 << PE4);

    // PWM Timer3
    TCCR3A = (1 << COM3B1) | (1 << WGM31);
    TCCR3B = (1 << WGM33) | (1 << WGM32) | (1 << CS30);

    ICR3 = 10000;
    OCR3B = 0;

    Keypad_Init();

    Stepper_Init();
    Stepper_Disable();

    init_LCD();
    clr_LCD();

    Stepper_Set_Angle(180);

    uint16_t nhiet_do;

    while (1) {
        char key = Keypad_GetKey();

        if (key != 0) {
            last_key_display = key;
            Handle_Key(key);
        }

        uint32_t adc_sum = 0;

        for (uint8_t n = 0; n < 10; n++) {
            adc_sum += read_ADC(0);
            _delay_us(50);
        }

        nhiet_do = ((adc_sum / 10) * 500UL) / 1023;

        Update_Fan_PWM(nhiet_do);

       if (fan_on == 1 && swing_on == 1 && current_pwm > 0) {
	       Stepper_Swing_Service();
	       } else {
	       Stepper_Disable();
       }

        LCD_Update(nhiet_do);

        // Gi?m t? 10ms xu?ng 1ms ho?c b? h?n ?? vòng l?p ch?y nhanh h?n
        // giúp ??ng c? nh?n ?? xung 1/16 ? t?c ?? th?c.
        _delay_ms(1);
	}
}

// =====================================================
// 1. KH?I THUTH?P D? LI?U (1)
// =====================================================
uint16_t read_ADC(unsigned int adc_channel) 
{
    ADMUX = (ADMUX & 0xE0) | adc_channel;

    ADCSRA |= (1 << ADSC);

    loop_until_bit_is_set(ADCSRA, ADIF);

    ADCSRA |= (1 << ADIF);

    return ADCW;
}

// =====================================================
// KEYPAD INIT - BAN QUET NGUOC
// =====================================================
// PC0-PC3 = ROW input pull-up
// PC4-PC7 = COL output idle HIGH
void Keypad_Init(void) {
    // Rows PC0-PC3 input
    KEYPAD_DDR &= ~ROW_MASK;

    // Cols PC4-PC7 output
    KEYPAD_DDR |= COL_MASK;

    // Rows pull-up
    KEYPAD_PORT |= ROW_MASK;

    // Cols idle HIGH
    KEYPAD_PORT |= COL_MASK;
}

// =====================================================
// QUET RAW KEYPAD - QUET COT, DOC HANG
// =====================================================
char Keypad_RawScan(void) {
    const char keymap[4][4] = {
        {'1', '2', '3', 'A'},
        {'4', '5', '6', 'B'},
        {'7', '8', '9', 'C'},
        {'*', '0', '#', 'D'}
    };

    for (uint8_t col = 0; col < 4; col++) {
        // Tat ca cot HIGH
        KEYPAD_PORT |= COL_MASK;

        // Keo cot hien tai LOW
        KEYPAD_PORT &= ~(1 << (col + 4));

        _delay_us(20);

        // Doc tung hang
        for (uint8_t row = 0; row < 4; row++) {
            if (bit_is_clear(KEYPAD_PIN, row)) {
                KEYPAD_PORT |= COL_MASK;
                return keymap[row][col];
            }
        }
    }

    KEYPAD_PORT |= COL_MASK;
    return 0;
}

// =====================================================
// DOC KEYPAD CO CHONG DOI
// =====================================================
char Keypad_GetKey(void) {
    static char last_raw = 0;
    static uint8_t stable_count = 0;
    static uint8_t key_down = 0;

    char raw = Keypad_RawScan();

    if (raw == last_raw) {
        if (stable_count < 10) {
            stable_count++;
        }
    } else {
        stable_count = 0;
        last_raw = raw;
    }

    // Giam nguong cho bat phim nhanh hon
    if (stable_count >= 1) {
        if (raw != 0 && key_down == 0) {
            key_down = 1;
            return raw;
        }

        if (raw == 0) {
            key_down = 0;
        }
    }

    return 0;
}

// =====================================================
// XU LY PHIM
// =====================================================
void Handle_Key(char key) {
    switch (key) {
        case '0':
            fan_on = 1 - fan_on;

            if (fan_on == 1) {
                fan_mode = FAN_MODE_TEMP;
                fan_level = 0;
            } else {
                target_pwm = 0;
                current_pwm = 0;
                OCR3B = 0;
                PORTE &= ~((1 << PE2) | (1 << PE3));

                swing_on = 0;
                Stepper_Disable();
            }
            break;

        case '1':
            fan_on = 1;
            fan_mode = FAN_MODE_FIXED1;
            fan_level = 1;
            last_fixed_level = 1;
            break;

        case '2':
            fan_on = 1;
            fan_mode = FAN_MODE_FIXED2;
            fan_level = 2;
            last_fixed_level = 2;
            break;

        case '3':
            fan_on = 1;
            fan_mode = FAN_MODE_FIXED3;
            fan_level = 3;
            last_fixed_level = 3;
            break;

        case '*':
            fan_on = 1;

            if (fan_mode == FAN_MODE_TEMP) {
                if (last_fixed_level == 1) {
                    fan_mode = FAN_MODE_FIXED1;
                    fan_level = 1;
                } else if (last_fixed_level == 2) {
                    fan_mode = FAN_MODE_FIXED2;
                    fan_level = 2;
                } else {
                    fan_mode = FAN_MODE_FIXED3;
                    fan_level = 3;
                }
            } else {
                fan_mode = FAN_MODE_TEMP;
                fan_level = 0;
            }
            break;

        case 'D':
            swing_on = 1 - swing_on;

            if (swing_on == 0) {
                Stepper_Disable();
            }
            break;

        case 'A':
            Stepper_Set_Angle(90);
            break;

        case 'B':
            Stepper_Set_Angle(180);
            break;

        case 'C':
            Stepper_Set_Angle(360);
            break;

        default:
            break;
    }
}

// =====================================================
// CAP NHAT PWM QUAT
// =====================================================
void Update_Fan_PWM(uint16_t nhiet_do) {
    if (fan_on == 0) {
        target_pwm = 0;
    } else {
        if (fan_mode == FAN_MODE_TEMP) {
            if (nhiet_do > 50) {
                target_pwm = 10000;
            } else if (nhiet_do >= 40) {
                target_pwm = 6000;
            } else if (nhiet_do >= 30) {
                target_pwm = 4000;
            } else {
                target_pwm = 0;
            }
        } else if (fan_mode == FAN_MODE_FIXED1) {
            target_pwm = 4000;
        } else if (fan_mode == FAN_MODE_FIXED2) {
            target_pwm = 6000;
        } else if (fan_mode == FAN_MODE_FIXED3) {
            target_pwm = 10000;
        }
    }

    if (target_pwm > 0) {
        PORTE |= (1 << PE2);
        PORTE &= ~(1 << PE3);
    }

    if (current_pwm < target_pwm) {
        current_pwm += 200;

        if (current_pwm > target_pwm) {
            current_pwm = target_pwm;
        }
    } else if (current_pwm > target_pwm) {
        if (current_pwm >= 200) {
            current_pwm -= 200;
        } else {
            current_pwm = 0;
        }
    }

    OCR3B = current_pwm;

    if (current_pwm == 0 && target_pwm == 0) {
        PORTE &= ~((1 << PE2) | (1 << PE3));
    }
}

// =====================================================
// STEPPER
// =====================================================
void Stepper_Init(void) {
    DDRB |= (1 << STEP_PIN) | (1 << DIR_PIN) | (1 << EN_PIN);

    PORTB &= ~(1 << STEP_PIN);
    PORTB &= ~(1 << DIR_PIN);

    Stepper_Disable();
}

void Stepper_Enable(void) {
    PORTB &= ~(1 << EN_PIN);
}

void Stepper_Disable(void) {
    PORTB |= (1 << EN_PIN);
}

void Stepper_OneStep(uint8_t direction) {
	Stepper_Enable();

	if (direction == 1) {
		PORTB |= (1 << DIR_PIN);
		} else {
		PORTB &= ~(1 << DIR_PIN);
	}

	// B?n xung nhanh h?n v?i _delay_us
	PORTB |= (1 << STEP_PIN);
	_delay_us(STEP_DELAY_US);

	PORTB &= ~(1 << STEP_PIN);
	_delay_us(STEP_DELAY_US);

	if (direction == 1) {
		current_pos_steps++;
		} else {
		current_pos_steps--;
	}
}

void Stepper_Set_Angle(uint16_t angle_deg) {
    swing_angle_deg = angle_deg;

    uint16_t total_steps = ((uint32_t)STEPS_PER_REV * angle_deg) / 360;

    if (total_steps < 2) {
        total_steps = 2;
    }

    swing_limit_steps = total_steps / 2;
}

void Stepper_Bring_Back_Into_Range(void) {
    if (current_pos_steps > swing_limit_steps) {
        Stepper_OneStep(0);
    } else if (current_pos_steps < -swing_limit_steps) {
        Stepper_OneStep(1);
    }
}

void Stepper_Swing_Service(void) {
    if (current_pos_steps > swing_limit_steps || current_pos_steps < -swing_limit_steps) {
        Stepper_Bring_Back_Into_Range();
        return;
    }

    if (swing_pausing == 1) {
        swing_pause_count++;

        if (swing_pause_count >= SWING_PAUSE_LOOP) {
            swing_pause_count = 0;
            swing_pausing = 0;

            if (swing_dir == 1) {
                swing_dir = 0;
            } else {
                swing_dir = 1;
            }
        }

        return;
    }

    if (swing_dir == 1 && current_pos_steps >= swing_limit_steps) {
        swing_pausing = 1;
        return;
    }

    if (swing_dir == 0 && current_pos_steps <= -swing_limit_steps) {
        swing_pausing = 1;
        return;
    }

    Stepper_OneStep(swing_dir);
}


// =====================================================
// LCD
// =====================================================
// =====================================================
// LCD
// =====================================================
void LCD_Update(uint16_t nhiet_do) {
	move_LCD(1, 1);
	printf_LCD("T:%d\337C ", nhiet_do);

	move_LCD(1, 9);
	if (fan_on == 1) {
		putStr_LCD("ON ");
		} else {
		putStr_LCD("OFF");
	}

	// Hi?n th? % t?c ?? qu?t (chi?m 4 ô ? cu?i hàng 1: v? trí 13, 14, 15, 16)
	move_LCD(1, 13);
	uint8_t speed_percent = current_pwm / 100;
	// Dùng %3d ?? c?n ph?i s?, thêm %% ?? in ra ký t? '%'
	// Ví d?: "  0%", " 40%", "100%"
	printf_LCD("%3d%%", speed_percent);

	move_LCD(2, 1);
	if (fan_on == 0) {
		putStr_LCD("FAN:OFF ");
		} else {
		if (fan_mode == FAN_MODE_TEMP) {
			putStr_LCD("AUTO   ");
			} else {
			printf_LCD("GIO:%d  ", fan_level);
		}
	}

	move_LCD(2, 9);
	if (swing_on == 1) {
		// %-3d = in so can trai trong 3 o
		printf_LCD("SW:%-3d", swing_angle_deg);
		} else {
		putStr_LCD("SW:OFF");
	}
}
