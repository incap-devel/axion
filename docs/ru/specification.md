<sup><sub>АХТУНГ!!!!!!! СГЕНЕРИРОВАНО ИИ!!!!!</sub></sup>

# Спецификация языка программирования Axion

## Содержание

1. [Введение](#1-введение)
2. [Лексическая структура](#2-лексическая-структура)
3. [Типы данных](#3-типы-данных)
4. [Выражения](#4-выражения)
5. [Инструкции](#5-инструкции)
6. [Функции](#6-функции)
7. [Структуры](#7-структуры)
8. [Атрибуты](#8-атрибуты)
9. [Встроенный ассемблер](#9-встроенный-ассемблер)
10. [Модель памяти](#10-модель-памяти)
11. [Примеры](#11-примеры)

---

## 1. Введение

Axion — статически типизированный язык системного программирования, предназначенный для низкоуровневого программирования, разработки операционных систем и bare-metal приложений. Язык компилируется в LLVM IR и предоставляет прямой доступ к памяти, встроенный ассемблер и детальный контроль над генерацией кода.

---

## 2. Лексическая структура

### 2.1 Комментарии

```
// Однострочный комментарий до конца строки
/* Многострочный комментарий
   может занимать несколько строк */
```

### 2.2 Ключевые слова

Следующие идентификаторы зарезервированы как ключевые слова:

```
fn      return  if      else    while   let     const
as      use     asm     extern  struct  static
```

### 2.3 Типы-ключевые слова

```
i8   i16   i32   i64      // Знаковые целые
u8   u16   u32   u64      // Беззнаковые целые
f32  f64                  // Числа с плавающей точкой
bool                      // Логический тип (зарезервирован)
void                      // Тип void
```

### 2.4 Идентификаторы

```ebnf
identifier ::= (letter | '_') (letter | digit | '_')*
letter     ::= 'a'..'z' | 'A'..'Z'
digit      ::= '0'..'9'
```

Идентификаторы чувствительны к регистру. Примеры: `foo`, `Bar`, `_internal`, `value123`

### 2.5 Литералы

#### 2.5.1 Целочисленные литералы

```ebnf
integer_literal ::= decimal_literal | hex_literal | octal_literal | binary_literal

decimal_literal ::= digit+
hex_literal     ::= '0x' hex_digit+
octal_literal   ::= '0o' octal_digit+
binary_literal  ::= '0b' binary_digit+

hex_digit       ::= digit | 'a'..'f' | 'A'..'F'
octal_digit     ::= '0'..'7'
binary_digit    ::= '0' | '1'
```

Примеры:
```axion
42          // Десятичное
0xFF        // Шестнадцатеричное (255)
0o755       // Восьмеричное (493)
0b1010      // Двоичное (10)
```

#### 2.5.2 Литералы с плавающей точкой

```ebnf
float_literal ::= digit+ '.' digit+ [exponent]
exponent      ::= ('e' | 'E') ['+' | '-'] digit+
```

Примеры:
```axion
3.14
2.5e10
1.0e-5
```

#### 2.5.3 Строковые литералы

```ebnf
string_literal ::= '"' string_char* '"'
string_char    ::= escape_sequence | (любой символ кроме '"' или '\')

escape_sequence ::= '\n' | '\t' | '\r' | '\\' | '\'' | '\"'
                  | '\x' hex_digit hex_digit
```

Примеры:
```axion
"Привет, мир!"
"Строка 1\nСтрока 2"
"Табуляция\tздесь"
"\x41\x42\x43"    // "ABC"
```

### 2.6 Операторы и пунктуация

#### Арифметические операторы
```
+  -  *  /  %
```

#### Операторы сравнения
```
==  !=  <  >  <=  >=
```

#### Побитовые операторы
```
&  |  ^  ~  <<  >>
```

#### Логические операторы
```
&&  ||  !
```

#### Прочие операторы
```
=   as  |   ->  &   *   .   ?   :
```

#### Составное присваивание
```
+=  -=  *=  /=  %=  &=  |=  ^=  <<=  >>=
```

#### Пунктуация
```
(  )  {  }  [  ]  ,  ;  @  #
```

---

## 3. Типы данных

### 3.1 Примитивные типы

#### 3.1.1 Целочисленные типы

| Тип | Размер | Диапазон |
|------|------|-------|
| `i8`  | 8 бит | -128 до 127 |
| `i16` | 16 бит | -32,768 до 32,767 |
| `i32` | 32 бита | -2,147,483,648 до 2,147,483,647 |
| `i64` | 64 бита | -9,223,372,036,854,775,808 до 9,223,372,036,854,775,807 |
| `u8`  | 8 бит | 0 до 255 |
| `u16` | 16 бит | 0 до 65,535 |
| `u32` | 32 бита | 0 до 4,294,967,295 |
| `u64` | 64 бита | 0 до 18,446,744,073,709,551,615 |

#### 3.1.2 Типы с плавающей точкой

| Тип | Размер | Точность |
|------|------|-----------|
| `f32` | 32 бита | IEEE 754 одинарная точность |
| `f64` | 64 бита | IEEE 754 двойная точность |

#### 3.1.3 Тип Void

Тип `void` представляет отсутствие значения. Используется как возвращаемый тип для функций, которые не возвращают значение.

### 3.2 Типы-указатели

```ebnf
pointer_type ::= '*' type
```

Указатели хранят адреса памяти. Примеры:
```axion
*i32        // Указатель на i32
*u8         // Указатель на u8 (часто используется для строк)
**i64       // Указатель на указатель на i64
*void       // Указатель на void (универсальный указатель)
```

### 3.3 Типы-массивы

```ebnf
array_type ::= '[' type ';' integer_literal ']'
```

Массивы — это последовательности элементов фиксированного размера. Примеры:
```axion
[i32; 10]       // Массив из 10 значений i32
[u8; 256]       // Массив из 256 байт
[[i32; 3]; 4]   // 2D массив: 4 массива по 3 значения i32
```

### 3.4 Структурные типы

Структуры — это пользовательские составные типы. См. [Раздел 7](#7-структуры).

---

## 4. Выражения

### 4.1 Литеральные выражения

Целочисленные, с плавающей точкой и строковые литералы являются выражениями.

```axion
42
3.14
"привет"
```

### 4.2 Идентификаторы-выражения

Имена переменных и функций являются выражениями.

```axion
x
my_function
```

### 4.3 Бинарные выражения

```ebnf
binary_expr ::= expr binary_op expr

binary_op ::= '+' | '-' | '*' | '/' | '%'
            | '&' | '|' | '^' | '<<' | '>>'
            | '==' | '!=' | '<' | '>' | '<=' | '>='
            | '&&' | '||'
```

Примеры:
```axion
a + b
x * y
flags & 0xFF
value << 2
a == b
x > 0 && y < 10
```

### 4.4 Унарные выражения

```ebnf
unary_expr ::= unary_op expr

unary_op ::= '-' | '!' | '~' | '*' | '&'
```

Примеры:
```axion
-x          // Отрицание
!flag       // Логическое НЕ
~bits       // Побитовое НЕ
*ptr        // Разыменование
&value      // Взятие адреса
```

### 4.5 Вызовы функций

```ebnf
call_expr ::= identifier '(' [expr (',' expr)*] ')'
```

Примеры:
```axion
foo()
add(1, 2)
malloc(size)
```

### 4.6 Приведение типов

```ebnf
cast_expr ::= expr 'as' type
```

Приведение типов преобразует значения между типами. Примеры:
```axion
x as i64            // Преобразование i32 в i64
ptr as *void        // Приведение типа указателя
value as u32        // Преобразование в беззнаковый тип
```

### 4.7 Индексирование

```ebnf
index_expr ::= expr '[' expr ']'
```

Доступ к элементам массива. Примеры:
```axion
array[0]
matrix[i][j]
buffer[offset + 1]
```

### 4.8 Доступ к полям

```ebnf
member_expr ::= expr '.' identifier
```

Доступ к полям структуры. Примеры:
```axion
point.x
process.pid
entry.address
```

### 4.9 Pipe-выражения

```ebnf
pipe_expr ::= expr '|' expr
```

Оператор pipe передает левое выражение как вход правому выражению. Чаще всего используется с `return`:

```axion
value | return      // Возврат значения из функции
x + y | return      // Возврат результата выражения
```

Также может использоваться со встроенным ассемблером:
```axion
addr | asm { "mov rax, [$1]" } | return
```

### 4.10 Присваивание

```ebnf
assignment_expr ::= expr '=' expr
                  | expr compound_assign_op expr

compound_assign_op ::= '+=' | '-=' | '*=' | '/=' | '%='
                     | '&=' | '|=' | '^=' | '<<=' | '>>='
```

Примеры:
```axion
x = 42
count += 1
flags |= 0x80
value <<= 2
```

### 4.11 Приоритет операторов

От высшего к низшему приоритету:

1. Доступ к полям (`.`), индексирование (`[]`), вызовы функций (`()`)
2. Унарные операторы (`-`, `!`, `~`, `*`, `&`)
3. Приведение типов (`as`)
4. Умножение, деление, остаток (`*`, `/`, `%`)
5. Сложение, вычитание (`+`, `-`)
6. Побитовые сдвиги (`<<`, `>>`)
7. Побитовое И (`&`)
8. Побитовое исключающее ИЛИ (`^`)
9. Побитовое ИЛИ (`|`)
10. Сравнение (`<`, `>`, `<=`, `>=`)
11. Равенство (`==`, `!=`)
12. Логическое И (`&&`)
13. Логическое ИЛИ (`||`)
14. Pipe (`|`)
15. Присваивание (`=`, `+=`, и т.д.)

---

## 5. Инструкции

### 5.1 Выражения-инструкции

Любое выражение с необязательной точкой с запятой может быть инструкцией.

```axion
foo()
x = 42
count += 1
```

**Примечание**: Точки с запятой необязательны в Axion.

### 5.2 Объявление переменных

```ebnf
var_decl ::= 'let' identifier ':' type '=' expr
```

Переменные по умолчанию неизменяемы. Примеры:
```axion
let x: i32 = 42
let name: *u8 = "Алиса" as *u8
let buffer: [u8; 256] = [0; 256]
```

### 5.3 Блоки

```ebnf
block ::= '{' statement* '}'
```

Блоки группируют несколько инструкций. Примеры:
```axion
{
    let x: i32 = 10
    let y: i32 = 20
    x + y | return
}
```

### 5.4 Условные инструкции

```ebnf
if_stmt ::= 'if' expr block ['else' (if_stmt | block)]
```

Условное выполнение. Примеры:
```axion
if x > 0 {
    positive | return
}

if x > 0 {
    positive | return
} else {
    negative | return
}

if x > 0 {
    1 | return
} else if x < 0 {
    -1 | return
} else {
    0 | return
}
```

### 5.5 Циклы

```ebnf
while_stmt ::= 'while' expr block
```

Циклическое выполнение. Примеры:
```axion
while i < 10 {
    i = i + 1
}

while 1 == 1 {
    asm { "hlt" }
}
```

### 5.6 Возврат из функции

Инструкции возврата используют оператор pipe:

```axion
value | return
x + y | return
42 | return
```

### 5.7 Встроенный ассемблер

```ebnf
asm_stmt ::= 'asm' '{' string_literal+ '}'
```

Встраивание ассемблерного кода напрямую. Примеры:
```axion
asm { "hlt" }
asm { "mov rax, 0" "ret" }
```

См. [Раздел 9](#9-встроенный-ассемблер) для подробностей.

---

## 6. Функции

### 6.1 Объявление функций

```ebnf
function_decl ::= 'fn' identifier '(' [parameter (',' parameter)*] ')' '=>' type block

parameter ::= identifier ':' type
```

Примеры:
```axion
fn add(a: i32, b: i32) => i32 {
    a + b | return
}

fn greet(name: *u8) => void {
    puts(name)
}

fn factorial(n: i32) => i32 {
    if n <= 1 {
        1 | return
    } else {
        let prev: i32 = factorial(n - 1)
        n * prev | return
    }
}
```

### 6.2 Внешние функции

```ebnf
extern_decl ::= 'extern' 'fn' identifier '(' [parameter (',' parameter)*] ')' '=>' type
```

Объявление функций, определенных извне (например, функции библиотеки C):

```axion
extern fn malloc(size: u64) => *void
extern fn free(ptr: *void) => void
extern fn puts(s: *u8) => i32
extern fn memcpy(dest: *void, src: *void, n: u64) => *void
```

### 6.3 Функция main

Точка входа для программ — функция `main`:

```axion
fn main() => i32 {
    0 | return
}
```

Для bare-metal приложений используйте `_start`:

```axion
fn _start() => void {
    // Инициализация ядра
}
```

---

## 7. Структуры

### 7.1 Объявление структур

```ebnf
struct_decl ::= 'struct' identifier '{' field (',' field)* [','] '}'

field ::= identifier ':' type
```

Примеры:
```axion
struct Point {
    x: i32,
    y: i32,
}

struct Process {
    pid: u64,
    state: u32,
    stack_ptr: *void,
}

struct PageTableEntry {
    present: u64,
    writable: u64,
    user: u64,
    address: u64,
}
```

### 7.2 Использование структур

Доступ к полям через точечную нотацию:

```axion
let p: Point = Point { x: 10, y: 20 }
let x_coord: i32 = p.x

let proc: Process = Process {
    pid: 1,
    state: 0,
    stack_ptr: 0xFFFF800000000000 as *void,
}
```

---

## 8. Атрибуты

Атрибуты предоставляют метаданные для объявлений и управляют генерацией кода.

### 8.1 Атрибут section

```ebnf
section_attr ::= '!section' '(' string_literal ')'
```

Размещение кода или данных в определенных секциях ELF:

```axion
!section(".text.boot")
fn boot_entry() => void {
    // Размещается в секции .text.boot
}

!section(".data")
static KERNEL_STACK: [u8; 4096] = [0; 4096]
```

### 8.2 Атрибут used

```ebnf
used_attr ::= '!used'
```

Предотвращает удаление неиспользуемых символов компилятором:

```axion
!section(".data") !used
static BASE_REVISION: [u64; 3] = [
    0xf9562b2d5c95a6c8 as u64,
    0x6a7b384944536bdc as u64,
    3 as u64,
]
```

### 8.3 Статические переменные

```ebnf
static_decl ::= [attribute]* 'static' identifier ':' type '=' expr
```

Глобальные переменные со статической длительностью хранения:

```axion
static BUFFER: [u8; 1024] = [0; 1024]
static COUNTER: i32 = 0
```

---

## 9. Встроенный ассемблер

### 9.1 Блоки ассемблера

Встроенный ассемблер позволяет встраивать сырые ассемблерные инструкции:

```axion
asm {
    "mov rax, 0"
    "ret"
}
```

### 9.2 Ассемблер с входными данными

Используйте синтаксис `@variable` для ссылки на переменные Axion:

```axion
fn mem_write32(addr: u64, val: u32) => void {
    asm {
        "mov r8, @addr"
        "mov r9d, @val"
        "mov dword ptr [r8], r9d"
    }
}
```

### 9.3 Ассемблерные выражения

Ассемблер может использоваться в выражениях с оператором pipe:

```axion
fn mem_read64(addr: u64) => u64 {
    addr | asm {
        "mov rax, qword ptr [$1]"
    } | return
}
```

`$1` ссылается на входное значение из pipe.

---

## 10. Модель памяти

### 10.1 Операции с указателями

Указатели могут быть разыменованы и присвоены:

```axion
let ptr: *i32 = malloc(4 as u64) as *i32
*ptr = 123                  // Запись через указатель
let value: i32 = *ptr       // Чтение через указатель
free(ptr as *void)
```

### 10.2 Оператор взятия адреса

Получение адреса переменной:

```axion
let x: i32 = 42
let ptr: *i32 = &x
```

### 10.3 Доступ к массивам

Доступ к массивам через квадратные скобки:

```axion
let arr: [i32; 5] = [1, 2, 3, 4, 5]
let first: i32 = arr[0]
arr[2] = 10
```

### 10.4 Безопасность памяти

Axion не предоставляет автоматическую безопасность памяти. Программисты ответственны за:
- Проверку границ при доступе к массивам
- Предотвращение использования после освобождения
- Избежание разыменования нулевых указателей
- Управление выделением и освобождением памяти

---

## 11. Примеры

### 11.1 Hello World

```axion
extern fn puts(s: *u8) => i32

fn main() => i32 {
    puts("Привет, мир!" as *u8)
    0 | return
}
```

### 11.2 Факториал

```axion
fn factorial(n: i32) => i32 {
    if n <= 1 {
        1 | return
    } else {
        let prev: i32 = factorial(n - 1)
        n * prev | return
    }
}

fn main() => i32 {
    let result: i32 = factorial(5)
    result | return
}
```

### 11.3 Фибоначчи

```axion
fn fibonacci(n: i32) => i32 {
    if n <= 1 {
        n | return
    } else {
        let a: i32 = fibonacci(n - 1)
        let b: i32 = fibonacci(n - 2)
        a + b | return
    }
}
```

### 11.4 Манипуляция указателями

```axion
extern fn malloc(size: u64) => *void
extern fn free(ptr: *void) => void

fn allocate_and_fill() => i32 {
    let ptr: *i32 = malloc(4 as u64) as *i32
    *ptr = 42
    let value: i32 = *ptr
    free(ptr as *void)
    value | return
}
```

### 11.5 Структуры

```axion
struct Point {
    x: i32,
    y: i32,
}

fn distance_squared(p1: Point, p2: Point) => i32 {
    let dx: i32 = p2.x - p1.x
    let dy: i32 = p2.y - p1.y
    dx * dx + dy * dy | return
}

fn main() => i32 {
    let p1: Point = Point { x: 0, y: 0 }
    let p2: Point = Point { x: 3, y: 4 }
    let dist_sq: i32 = distance_squared(p1, p2)
    dist_sq | return
}
```

---

## Приложение A: Сводка грамматики

```ebnf
program ::= (struct_decl | function_decl | extern_decl | static_decl)*

struct_decl ::= 'struct' identifier '{' field (',' field)* [','] '}'
field ::= identifier ':' type

function_decl ::= 'fn' identifier '(' [parameter (',' parameter)*] ')' '=>' type block
extern_decl ::= 'extern' 'fn' identifier '(' [parameter (',' parameter)*] ')' '=>' type
parameter ::= identifier ':' type

static_decl ::= [attribute]* 'static' identifier ':' type '=' expr

statement ::= var_decl | expr_stmt | return_stmt | if_stmt | while_stmt | block | asm_stmt

var_decl ::= 'let' identifier ':' type '=' expr
expr_stmt ::= expr [';']
return_stmt ::= expr '|' 'return'
if_stmt ::= 'if' expr block ['else' (if_stmt | block)]
while_stmt ::= 'while' expr block
block ::= '{' statement* '}'
asm_stmt ::= 'asm' '{' string_literal+ '}'

expr ::= assignment
assignment ::= pipe ('=' | '+=' | '-=' | '*=' | '/=' | '%=' | '&=' | '|=' | '^=' | '<<=' | '>>=') assignment | pipe
pipe ::= cast ('|' cast)*
cast ::= logical_or ('as' type)*
logical_or ::= logical_and ('||' logical_and)*
logical_and ::= bitwise_or ('&&' bitwise_or)*
bitwise_or ::= bitwise_xor ('|' bitwise_xor)*
bitwise_xor ::= bitwise_and ('^' bitwise_and)*
bitwise_and ::= equality ('&' equality)*
equality ::= comparison (('==' | '!=') comparison)*
comparison ::= shift (('<' | '>' | '<=' | '>=') shift)*
shift ::= term (('<<' | '>>') term)*
term ::= factor (('+' | '-') factor)*
factor ::= unary (('*' | '/' | '%') unary)*
unary ::= ('-' | '!' | '~' | '*' | '&') unary | call
call ::= primary ('(' [expr (',' expr)*] ')' | '[' expr ']' | '.' identifier)*
primary ::= integer_literal | float_literal | string_literal | identifier | '(' expr ')'

type ::= primitive_type | pointer_type | array_type | identifier
primitive_type ::= 'i8' | 'i16' | 'i32' | 'i64' | 'u8' | 'u16' | 'u32' | 'u64' | 'f32' | 'f64' | 'void'
pointer_type ::= '*' type
array_type ::= '[' type ';' integer_literal ']'

attribute ::= '!section' '(' string_literal ')' | '!used'
```

---

## Приложение B: Зарезервированные ключевые слова

```
as      asm     bool    const   else    extern  f32
f64     fn      i8      i16     i32     i64     if
let     return  static  struct  u8      u16     u32
u64     use     void    while
```

---

**Конец спецификации**
