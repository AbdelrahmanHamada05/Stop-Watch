/*
 * Stop Watch / Countdown Timer
 * Target: ATmega32
 * Clock: 16 MHz
 *
 * Six multiplexed seven-segment digits display HH:MM:SS.
 * Timer1 Compare A generates a one-second time base.
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#define DIGIT_SELECT_MASK   0x3FU
#define BCD_MASK            0x0FU

#define MODE_COUNT_UP_PIN   PD4
#define MODE_COUNT_DOWN_PIN PD5
#define ALARM_PIN           PD0

#define RESET_BUTTON_PIN    PD2  /* INT0, active low */
#define PAUSE_BUTTON_PIN    PD3  /* INT1, active high */
#define RESUME_BUTTON_PIN   PB2  /* INT2, active low */

#define BUTTON_MODE_PIN     PB7
#define BUTTON_HOUR_UP      PB1
#define BUTTON_HOUR_DOWN    PB0
#define BUTTON_MIN_UP       PB4
#define BUTTON_MIN_DOWN     PB3
#define BUTTON_SEC_UP       PB6
#define BUTTON_SEC_DOWN     PB5

/* Shared by foreground code and interrupt handlers. */
static volatile unsigned char seconds = 0;
static volatile unsigned char minutes = 0;
static volatile unsigned char hours = 0;
static volatile unsigned char canSetTime = 0;

/* Take a consistent snapshot, then multiplex all six display digits. */
static void sevenSegment(void)
{
    unsigned char displaySeconds;
    unsigned char displayMinutes;
    unsigned char displayHours;
    unsigned char savedSREG = SREG;

    cli();
    displaySeconds = seconds;
    displayMinutes = minutes;
    displayHours = hours;
    SREG = savedSREG;

    PORTA &= (unsigned char)~DIGIT_SELECT_MASK;
    PORTC = (PORTC & 0xF0U) | (displaySeconds % 10U);
    PORTA |= (1U << 5);
    _delay_us(500);

    PORTA &= (unsigned char)~DIGIT_SELECT_MASK;
    PORTC = (PORTC & 0xF0U) | (displaySeconds / 10U);
    PORTA |= (1U << 4);
    _delay_us(500);

    PORTA &= (unsigned char)~DIGIT_SELECT_MASK;
    PORTC = (PORTC & 0xF0U) | (displayMinutes % 10U);
    PORTA |= (1U << 3);
    _delay_us(500);

    PORTA &= (unsigned char)~DIGIT_SELECT_MASK;
    PORTC = (PORTC & 0xF0U) | (displayMinutes / 10U);
    PORTA |= (1U << 2);
    _delay_us(500);

    PORTA &= (unsigned char)~DIGIT_SELECT_MASK;
    PORTC = (PORTC & 0xF0U) | (displayHours % 10U);
    PORTA |= (1U << 1);
    _delay_us(500);

    PORTA &= (unsigned char)~DIGIT_SELECT_MASK;
    PORTC = (PORTC & 0xF0U) | (displayHours / 10U);
    PORTA |= (1U << 0);
    _delay_us(500);
}

/* Timer1 CTC: 16 MHz / 1024 = 15625 ticks per second. */
static void timer1Init(void)
{
    TCCR1A = 0;
    TCCR1B = 0;
    TCNT1 = 0;
    OCR1A = 15624U;

    /* Clear a pending Compare A flag before enabling the interrupt. */
    TIFR = (1U << OCF1A);
    TIMSK |= (1U << OCIE1A);

    /* Start Timer1 in CTC mode with a 1024 prescaler. */
    TCCR1B = (1U << WGM12) | (1U << CS12) | (1U << CS10);
}

/* INT0: falling-edge reset button with the internal pull-up enabled. */
static void resetInterruptInit(void)
{
    DDRD &= (unsigned char)~(1U << RESET_BUTTON_PIN);
    PORTD |= (1U << RESET_BUTTON_PIN);

    MCUCR &= (unsigned char)~((1U << ISC00) | (1U << ISC01));
    MCUCR |= (1U << ISC01);

    GIFR = (1U << INTF0);
    GICR |= (1U << INT0);
}

/* INT1: rising-edge pause button; circuit supplies the inactive low level. */
static void pauseInterruptInit(void)
{
    DDRD &= (unsigned char)~(1U << PAUSE_BUTTON_PIN);
    PORTD &= (unsigned char)~(1U << PAUSE_BUTTON_PIN);

    MCUCR &= (unsigned char)~((1U << ISC10) | (1U << ISC11));
    MCUCR |= (1U << ISC10) | (1U << ISC11);

    GIFR = (1U << INTF1);
    GICR |= (1U << INT1);
}

/* INT2: falling-edge resume button with the internal pull-up enabled. */
static void resumeInterruptInit(void)
{
    DDRB &= (unsigned char)~(1U << RESUME_BUTTON_PIN);
    PORTB |= (1U << RESUME_BUTTON_PIN);

    MCUCSR &= (unsigned char)~(1U << ISC2);

    GIFR = (1U << INTF2);
    GICR |= (1U << INT2);
}

/*
 * Update a time field only while paused. The critical section prevents an
 * interrupt from interleaving a read-modify-write. Increment wraps at the
 * field's valid limit; decrement saturates at zero.
 */
static void adjustField(volatile unsigned char *field,
                        unsigned char limit,
                        unsigned char increment)
{
    unsigned char savedSREG = SREG;

    cli();

    if (canSetTime != 0U)
    {
        if (increment != 0U)
        {
            *field = (unsigned char)((*field + 1U) % limit);
        }
        else if (*field > 0U)
        {
            (*field)--;
        }
    }

    SREG = savedSREG;
}

/* Switch between count-up and count-down while paused. */
static void toggleCountDirection(void)
{
    unsigned char savedSREG = SREG;

    cli();

    if (canSetTime != 0U)
    {
        PORTD ^= (1U << MODE_COUNT_UP_PIN) | (1U << MODE_COUNT_DOWN_PIN);
    }

    SREG = savedSREG;
}

ISR(INT0_vect)
{
    seconds = 0;
    minutes = 0;
    hours = 0;
    PORTD &= (unsigned char)~(1U << ALARM_PIN);
}

ISR(INT1_vect)
{
    /* Stop the Timer1 clock without clearing the timer counter. */
    TCCR1B &= (unsigned char)~((1U << CS12) | (1U << CS11) | (1U << CS10));
    TIFR = (1U << OCF1A);

    canSetTime = 1;
    PORTD &= (unsigned char)~(1U << ALARM_PIN);
}

ISR(INT2_vect)
{
    /* Resume Timer1 using the configured /1024 prescaler. */
    TCCR1B = (TCCR1B & (unsigned char)~((1U << CS12) |
                                        (1U << CS11) |
                                        (1U << CS10))) |
             (1U << CS12) | (1U << CS10);

    canSetTime = 0;
    PORTD &= (unsigned char)~(1U << ALARM_PIN);
}

ISR(TIMER1_COMPA_vect)
{
    if ((PORTD & (1U << MODE_COUNT_UP_PIN)) != 0U)
    {
        PORTD &= (unsigned char)~(1U << ALARM_PIN);

        seconds++;
        if (seconds >= 60U)
        {
            seconds = 0;
            minutes++;
        }

        if (minutes >= 60U)
        {
            minutes = 0;
            hours++;
        }

        if (hours >= 24U)
        {
            hours = 0;
        }
    }
    else if ((PORTD & (1U << MODE_COUNT_DOWN_PIN)) != 0U)
    {
        if ((hours > 0U) || (minutes > 0U) || (seconds > 0U))
        {
            if (seconds > 0U)
            {
                seconds--;
            }
            else
            {
                seconds = 59U;

                if (minutes > 0U)
                {
                    minutes--;
                }
                else
                {
                    minutes = 59U;

                    if (hours > 0U)
                    {
                        hours--;
                    }
                }
            }
        }
        else
        {
            /* Countdown reached 00:00:00. */
            PORTD |= (1U << ALARM_PIN);
        }
    }
}

int main(void)
{
    unsigned char buttonHandled = 0;

    /* Six digit-select outputs on PORTA, BCD nibble on PORTC. */
    DDRA |= DIGIT_SELECT_MASK;
    DDRC = (DDRC & 0xF0U) | BCD_MASK;

    PORTA = (PORTA & 0xC0U) | DIGIT_SELECT_MASK;
    PORTC &= 0xF0U;

    /* PD0 is alarm; PD4/PD5 hold the count direction state. */
    DDRD |= (1U << ALARM_PIN) |
            (1U << MODE_COUNT_UP_PIN) |
            (1U << MODE_COUNT_DOWN_PIN);
    DDRD &= (unsigned char)~((1U << RESET_BUTTON_PIN) |
                             (1U << PAUSE_BUTTON_PIN));

    PORTD |= (1U << MODE_COUNT_UP_PIN);
    PORTD &= (unsigned char)~((1U << MODE_COUNT_DOWN_PIN) |
                              (1U << ALARM_PIN));

    /* PORTB buttons are active-low inputs with internal pull-ups. */
    DDRB = 0x00U;
    PORTB = 0xFFU;

    timer1Init();
    resetInterruptInit();
    pauseInterruptInit();
    resumeInterruptInit();

    /* Enable interrupts only after all peripherals are configured. */
    sei();

    while (1)
    {
        if (canSetTime != 0U)
        {
            if ((PINB & (1U << BUTTON_MODE_PIN)) == 0U)
            {
                if (buttonHandled == 0U)
                {
                    toggleCountDirection();
                    buttonHandled = 1U;
                }
            }
            else if ((PINB & (1U << BUTTON_HOUR_UP)) == 0U)
            {
                if (buttonHandled == 0U)
                {
                    adjustField(&hours, 24U, 1U);
                    buttonHandled = 1U;
                }
            }
            else if ((PINB & (1U << BUTTON_HOUR_DOWN)) == 0U)
            {
                if (buttonHandled == 0U)
                {
                    adjustField(&hours, 24U, 0U);
                    buttonHandled = 1U;
                }
            }
            else if ((PINB & (1U << BUTTON_MIN_UP)) == 0U)
            {
                if (buttonHandled == 0U)
                {
                    adjustField(&minutes, 60U, 1U);
                    buttonHandled = 1U;
                }
            }
            else if ((PINB & (1U << BUTTON_MIN_DOWN)) == 0U)
            {
                if (buttonHandled == 0U)
                {
                    adjustField(&minutes, 60U, 0U);
                    buttonHandled = 1U;
                }
            }
            else if ((PINB & (1U << BUTTON_SEC_UP)) == 0U)
            {
                if (buttonHandled == 0U)
                {
                    adjustField(&seconds, 60U, 1U);
                    buttonHandled = 1U;
                }
            }
            else if ((PINB & (1U << BUTTON_SEC_DOWN)) == 0U)
            {
                if (buttonHandled == 0U)
                {
                    adjustField(&seconds, 60U, 0U);
                    buttonHandled = 1U;
                }
            }
            else
            {
                buttonHandled = 0U;
            }
        }
        else
        {
            buttonHandled = 0U;
        }

        sevenSegment();
    }

    return 0;
}
