#include <avr/io.h>
#include <util/delay.h>
#include <avr/interrupt.h>
unsigned char seconds = 0, minutes = 0,hours = 0;
unsigned char can = 0;
void sevenSegment(void){
	PORTA &= 0xC0;
	PORTC = (PORTC & 0xF0) | seconds % 10;
	PORTA |= (1 << 5);
	_delay_us(500);
	PORTA &= 0xC0;
	PORTC = (PORTC & 0xF0) | seconds / 10;
	PORTA |= (1 << 4);
	_delay_us(500);
	PORTA &= 0xC0;
	PORTC = (PORTC & 0xF0) | minutes % 10;
	PORTA |= (1 << 3);
	_delay_us(500);
	PORTA &= 0xC0;
	PORTC = (PORTC & 0xF0) | minutes / 10;
	PORTA |= (1 << 2);
	_delay_us(500);
	PORTA &= 0xC0;
	PORTC = (PORTC & 0xF0) | hours % 10;
	PORTA |= (1 << 1);
	_delay_us(500);
	PORTA &= 0xC0;
	PORTC = (PORTC & 0xF0) | hours / 10;
	PORTA |= (1 << 0);
	_delay_us(500);
}
void timer1(void){
	TCCR1A |= (1 << FOC1A);
	TCCR1B |= (1 << WGM12) | (1 << CS12) | (1 << CS10);
	TCNT1 = 0;
	OCR1A = 15624;
	TIMSK |= (1 << OCIE1A);
	SREG |= (1 << 7);
}
void reset(void){
	DDRD &= ~(1 << PD2);
	PORTD |= (1 << PD2);
	MCUCR |= (1 << ISC01);
	GICR |= (1 << INT0);
}
void pause(void){
	DDRD &= ~(1 << PD3);
	PORTD &= ~(1 << PD3);
	MCUCR |= (1 << ISC10) | (1 << ISC11);
	GICR |= (1 << INT1);
}
void resume(void){
	DDRB &= ~(1 << PB2);
	PORTB |= (1 << PB2);
	MCUCSR &= ~(1 << ISC2);
	GICR |= (1 << INT2);
}
ISR(INT0_vect){   // Reset
    seconds = 0;
    minutes = 0;
    hours   = 0;
    PORTD &= ~(1 << PD0);
}
ISR(INT1_vect){
	TCCR1B &= ~(1 << CS10);
	TCCR1B &= ~(1 << CS11);
	TCCR1B &= ~(1 << CS12);
	can = 1;
	PORTD &= ~(1 << PD0);
}
ISR(INT2_vect) {
    TCCR1B |= (1 << CS12) | (1 << CS10);
	TCCR1B &= ~(1 << CS11);
    PORTD &= ~(1 << PD0);
    can = 0;
}

ISR(TIMER1_COMPA_vect){
	if(PORTD & (1 << PD4)){
		PORTD &= ~(1 << PD0);
		seconds++;
		if (seconds >= 60) {
			seconds = 0;
			minutes++;
		}
		if (minutes >= 60) {
			minutes = 0;
			hours++;
		}
		if (hours >= 24) {
			hours = 0;
		}
	}
	else if(PORTD & (1 << PD5)){
		if(hours > 0 || minutes > 0 || seconds > 0){
			if (seconds > 0) {
				seconds--;
			}
			else {
				seconds = 59;
				if(minutes > 0){
					minutes--;
				}
				else{
					minutes = 59;
					if (hours > 0){
						hours--;
					}
				}
			}
		}
		else{
			PORTD |= (1 << PD0);

		}
	}
}
int main(void){
    DDRA |= 0x3F;    // PA0–PA5 as digit select outputs
    DDRC |= 0x0F;    // PC0–PC3 as BCD data outputs
    PORTA |= 0x3F;
    PORTC = (PORTC & 0xF0) | 0x00;
    DDRD |= (1 << PD4) | (1 << PD5) | (1 << PD0);
    PORTD |= (1 << PD4);
    PORTD &= ~(1 << PD5);
    PORTD &= ~(1 << PD0);
    DDRB = 0x00;
    PORTB |= 0xFF;
    SREG |= (1 << 7);
    timer1();
    reset();
    pause();
    resume();
    unsigned char flag = 0;
	while(1){

		if(can == 1){
			if(!(PINB & (1 << PB7))){
			    if(flag == 0){
			        PORTD ^= (1 << PD4);
			        PORTD ^= (1 << PD5);
			        flag = 1;
			    }
			}
			else if(!(PINB & (1 << PB1))){
				if(flag == 0){
					hours++;
					flag = 1;
				}
			}
			else if(!(PINB & (1 << PB0))){
				if(flag == 0){
					if(hours > 0){
						hours--;
					}
					flag = 1;
				}
			}
			else if(!(PINB & (1 << PB4))){
				if(flag == 0){
					if(minutes < 59){
						minutes++;
					}
					flag = 1;
				}
			}
			else if(!(PINB & (1 << PB3))){
				if(flag == 0){
					if(minutes > 0){
						minutes--;
					}
					flag = 1;
				}
			}
			else if(!(PINB & (1 << PB6))){
				if(flag == 0){
					if(seconds < 59){
						seconds++;
					}
					flag = 1;
				}
			}
			else if(!(PINB & (1 << PB5))){
				if(flag == 0){
					if(seconds > 0){
						seconds--;
					}
					flag = 1;
				}
			}
			else{
				flag = 0;
			}
		}
		else{
			flag = 0;
		}
		sevenSegment();
	}
}
