# Parsecpp

- https://serokell.io/blog/parser-combinators-in-haskell#what-is-a-parser-combinator-and-why-use-them%3F

Для начала нужно решить задачу `parsecpp-constants`
---

Предположим мы хотим научиться парсить ipv4 адреса. Какие опции у нас есть?

- Написать руками
- Bison, Yacc, etc.
- Parser combinators

---

# Bison
From https://github.com/vxmdesign/microjson/tree/master

С помощью bison можно сгенерировать кoд на одном из поддерживаемых языков на основе описания грамматики

```
%{
#include <stdio.h>
#include <stdlib.h>

void yyerror(const char *msg);
int yylex(void);

unsigned char octets[4];
%}

%union {
    int num;
}

%token <num> NUMBER
%token DOT

%type <num> octet

%%

input:
    ipv4_address    { printf("IPv4: %d.%d.%d.%d\n", 
                          octets[0], octets[1], octets[2], octets[3]);
                    }
    | error         { yyerror("Invalid IPv4 address"); }
;

ipv4_address:
    octet DOT octet DOT octet DOT octet
    {
        octets[0] = $1;
        octets[1] = $3;
        octets[2] = $5;
        octets[3] = $7;
    }
;

octet:
    NUMBER
    {
        if ($1 < 0 || $1 > 255) {
            yyerror("Octet value out of range (0-255)");
            YYERROR;
        }
        $$ = $1;
    }
;

%%

void yyerror(const char *msg) {
    fprintf(stderr, "Error: %s\n", msg);
}

int main() {
    return yyparse();
}
```
---

# Parsec

Для haskell, существует библиотека `parsec`, которая предоставляет DSL для описания парсеров внутри языка.

```haskell
import Text.Parsec
import Text.Parsec.String (Parser)
import Control.Applicative ((<$>), (<*>), (<*))
import Data.Char (digitToInt)

segment :: Parser Int
segment = read <$> many1 digit >>= \n ->
  if n >= 0 && n <= 255
    then return n
    else fail "Segment out of range (must be 0-255)"

dot = char '.'

ipv4Parser :: Parser (Int, Int, Int, Int)
ipv4Parser = (,,,) <$> segment <* dot
                   <*> segment <* dot
                   <*> segment <* dot
                   <*> segment
```

Для многих языков существуют аналоги

---

# Parsecpp

В этом задании мы напишем аналог `parsec` для c++ и назовем его `parsecpp`

Определим парсер как тип, у которого перегружен operator():
operator() будет возвращать `ParseResult`

```c++
    template <typename T>
    using ParseResult = std::expected<Output<T>, ParseError>;
```
Т.е. парсер принимает на вход некоторый input, и возвращает либо распаршенное значение вместе с оставшимся input-ом, либо ошибку парсинга.

```c++
    using Input = std::string_view;

    template <typename T>
    struct Output {
        T val;
        Input tail;
    }

    template <typename T>
    using TParseResult = std::expected<Output<T>, ParseError>;

    template <typename TParser>
    concept CParser = std::invocable<TParser, Input>;
```

```c++
    struct ParseError {
        std::string error_message;
        std::string_view rest;
    };

```
Для простоты определим ParseError, как структуру состоящую из произвольного сообщения об ошибке, и оставшегося input-а
---

# Его можно использовать так:

```c++
auto line = readline();
auto result = parser(line);
if (result.has_value()) {
    //Parsed sucessefully
} else {
    //Report error
}

```

---
# Parsecpp будет предоставлять небольшие строительные блоки для построения собственных парсеров
Отметим, что парсеры не будут хранить никакой-инфромации в полях структур. Любой парсер построенный из строительных блоков будет однозначно задаваться его типом. Это позволит нам на этапе компиляции анализировать построеные парсеры, или как-то их преобразовывать, не боясь потерять информацию.
---

# 0. Значения как типы

`parsecpp-constants`
---
# 1. Базовые парсеры
`parsecpp-basic`
Начнем с определения базовых парсеров:
### PAnyChar
PAnyChar, будет парсить любой символ, и возвращать ошибку только в случае пустой строки
```c++
    struct PAnyChar {
        static constexpr ParseResult<char> operator()(Input in) noexcept;
    };

```

```c++
    auto parser = PAnyChar{};
    parser("abc") // ok -> result = {'a', "bc"}
    parser("") // error -> EOF
```

### PChar
```c++
    template <char C>
    struct PChar{
        ...
    };
```

Парсер PChar будет принимать на вход только один конкретный символ, иначе возвращать ошибку

```c++
    auto parser = PChar<'a'>{};
    std::string input0 = "abcd";
    std::string input1 = "bcd";
    std::string input2 = "";

    parser("abcd") // ok -> result = {'a', "bcd"};
    parser("bcd") // error -> unexpected symbol 'b';
    parser("") // error -> EOF;
```

### PString
PString будет работать аналогично, но принимать на вход некоторую строку. Тут нам понадобятся compile-time строки из предыдущего пункта.

```c++
    template <char... chars>
    struct PString {
       ...

       explicit PString(SString<chars...>) {};
    };

```

```c++
    auto parser = PString<'a', 'b', 'c'>{};
    auto abc = SString<'a', 'b', 'c'>{};
    auto same_parser = PString{abc};

    parser("abcd") // ok -> result = {"abc", "d"};
    parser("abdasd") // error -> strings do not match;
```

### PEof
Для начала определим новый возвращаемый тип - Unit
```c++
    struct Unit {};
```
Это будет наш аналог `void`, с той лишь разницей, что мы сможем создавать объекты типа `Unit`

PEof - простой парсер он возвращает Unit на пустой строке, и ошибку во всех остальных случаях.
Когда мы дойдем до комбинирования парсеров, PEof позволит нам проверять что input закончился

```c++
    auto parser = PEof{};
    parser("asdf") // error -> not eof
    parser("") -> ok {Unit{}, ""};
```
### PSomeChar
Парсер PSomeChar будет матчить один из символов из списка, например
```c++
    auto num = PSomeChar<'0', '1', ..., '9'>{};
    num('1abc') // ok -> {'1', "abc"}
    num('2abc') // ok -> {'2', "abc"}
    num('abc') // error = expected one of '0', ..., '9', got 'a'
```
- на самом деле `PChar` и `PAnyChar` это частные случаи `PSomeChar`, поэтому их реализация может состоять из одного `using`

# 2.Простейшие комбинаторы
`parsecpp-basic-combinators`
Для работы с типами вам скорее всего захочется определить структуры. Это позволит работать с типами как с объектами, и сильно упростит написание сложных комбинаторов
```c++
    template <typename T>
    SType {};

    template <typename... T>
    STypes {};
```

### PSkip
Иногда нам нужно "проглотить" какую-то часть инпута и проигнорировать результат.
Например, комбинатор PSeq который мы напишем позже будет последовательно вызывать все парсеры, складывая результат в tuple:
```c++
    auto parser = PSeq(PAnyChar{}, PChar<'.'>{}, PAnyChar{});

    parser('a.bc'); // ok -> result = {tuple{'a', '.', 'b'}, "c"};
```
Но допустим нас не интересует `.` между символами, мы только хотим проверить что она существует. Для этого воспользуемся комбинатором PSkip

```c++
    template <typename Parser>
    struct PSkip {
        explicit PSkip(Parser) {}

        ParseResult<Unit> operator()(Input in) ...
    };


    auto parser = PSeq(PAnyChar{}, PSkip(PChar<'.'>{}), PAnyChar{});

    parser('a.bc'); // ok -> result = {tuple{'a', Unit{}, 'b'}, "c"};
```
На самом деле комбинатор PSeq который мы напишем, будет игнорировать все значения типа Unit, поэтому результат будет выглядеть так:

```c++
    parser('a.bc'); // ok -> result = {tuple{'a', 'b'}, "c"};
    parser('a,bc'); // ok -> error = expected '.', got ',';
```

### PMaybe
Иногда мы не хотим кидать ошибку, а хотим сделать парсер либо возвращающий результат либо нет
```c++
    template <typename Parser>
    struct PMaybe {
    };
```

Для парсера возвращающего `ParseResult<T>`, комбинатор `PMaybe` будет конструировать парсер возвращающий
`ParseResult<std::optional<T>>`, и игнорирующий ошибки.

Например, вот так мы можем распарсить число от -9 до 9:
```c++
    auto num = PSomeChar<'0', ..., '9'>{};
    auto parser = PSeq(PMaybe(PChar<'-'>{}), num);
    parse('-1') // ok -> {tuple{optional<char>{'-'}, '1'}, ""}
    parse('1') // ok -> {tuple{optional<char>{}, '1'}, ""}
```

### PMany
С помощью PMany мы сможем парсить произвольное количество вхождений какого-то парсера, и складывать результат в какой-нибудь контейнер, допустим `std::deque`

Для удобства нам понадобится `SSizet`

```c++
    template <typename Parser, size_t Min, size_t Max>
    struct PMany {
        constexpr PMany(Parser, SSizet<Min>{}, SSizet<Max>{});
    };
```

```c++
    auto num = PSomeChar<'0', ..., '9'>{};
    auto parser = PMany(num, 2_const, 4_const); //accept "00" to "9999"
    parser("abc") // error -> not enough num
    parser("1abc") // error -> not enough num
    parser("12abc") // ok -> {std::deque{'1', '2'}, "abc"};
    parser("1234abc") // ok -> {std::deque{'1', '2', '3', '4'}, "abc"};
    parser("12345abc") // ok -> {std::deque{'1', '2', '3', '4'}, "5abc"};
```
PMany будет пытаться прочитать новый элемент пока их количество меньше `Max`, или пока не вернулась ошибка
Если не удалось прочитать хотя бы `Min` элементов, PMany завершается с ошибкой

### PApply
Чтобы не таскать с собой артефакты парсинга, мы можем захотеть создать какой-то объект из распаршенной структуры
```c++
    template <typename Applier, typename Parser>
    struct PApply{
        constexpr PApply(Applier, Parser) {}
        ...
    };
```
Пусть `Parser` возвращает `ParseResult<T>`, тогда `Applier` - функтор принимающий объект типа T, и возвращающий `std::expected<U, std::string>`, т.е. либо у нас получилось успешно создать объект типа U из T, либо создание завершилось с ошибкой. `PApply` должен превращать `ParseResult<T>` в
`ParseResult<U>` и прокидывать дальше оставшийся инпут, а также прокидывать сообщение об ошибке в ParseError
```c++

std::expected<int, std::string> makeInt(tuple<optional<char>, deque<char>> num) {
    //parse int here
}

auto num = ...;
auto parser = PSeq(PMaybe(PChar<'-'>{}), num);
auto intParser = PApply(makeInt, parser);

parser("123") //ok -> result = {tuple{optional{}, deque{'1', '2', '3'}}, ""}
intParser("123") //ok -> result = {123, ""}

parser("-123") //ok -> result = {tuple{optional{'-'}, deque{'1', '2', '3'}}, ""}
intParser("-123") //ok -> result = {-123, ""}

```


При этом мы не будем сохранять объект типа `Applier`, когда нам понадобится его вызвать, мы создадим объект на месте, например так:
```c++
    ...
    Applier{}(parseResult)
    ...
```
Так мы сможем гарантировать что поведение парсера зависит только от его типа, а не от сохраненных полей. Соотвественно любой `Applier` который мы передадим не должен хранить состояние, т.е. не должен отличаться по семантике от свободной функции


# 3. Сложные комбинаторы
`parsecpp-advanced`
### PSeq
Напишем наконец PSeq.

PSeq будет последовательно вызывать свои парсеры, складывая результат в tuple. Если же возникла ошибка, PSeq вернет ее. Пусть парсеры переданные в PSeq имели типы: `ParseResult<T>, ParseResult<U>, ParseResult<T>`.
Тогда тип PSeq будет `ParserResult<tuple<T, U, T>>`

```c++
    template <typename... Parsers>
    struct PSeq {
        explicit PSeq(Parsers...) {}

        ...
    };
```

Основная сложность будет в пропуске `Unit`. Т.к. мы хотим игнорировать все парсеры возвращающие `Unit`, для парсеров с типами `ParseResult<Unit>, ParseResult<U>, ParseResult<T>`, тип PSeq будет `ParseResult<tuple<U, T>>`.

Если парсер типа `Unit` вернул ошибку, то она будет возвращена парсером `PSeq`, иначе результат `Unit` будет проигнорирован и оставшийся input будет передан следущему парсеру. Вам предстоит придумать как убрать все типы Unit из возвращаемого типа, а также придумать как пропускать результат, и
переходить к следущему парсеру.

```c++
    auto parser0 = PSeq(PChar<'a'>{}, PChar<'b'>{});
    auto parser1 = PSeq(PSkip(PChar<'a'>{}), PChar<'b'>{});

    parser0("abc") // ok -> result = {tuple{'a', 'b'}, "c"}
    parser1("abc") // ok -> result = {'b', "c"}

    parser0("Abc") //  error = expected 'a', got 'A'
    parser1("Abc") //  error = expected 'a', got 'A'
```

### PChoice
Комбинатор PChoice будет вызывать парсеры последовательно на одном же input, пока парсер не завершится успешно. Вслучае если все парсеры вернули ошибку, PChoice тоже вернет ошибку.
Возвращаемым типом для PChoice будет std::variant.
Но есть проблема: для `PSeq`, несколько парсеров одинакового типа хоть и не позволяли нам использовать `std::get<T>(tuple)` для получения значения, но оставляли `std::get<Idx>(tuple)`. Тогда как std::variant, в котором встречаются одинаковые типы пользоваться невозможно. Вашей задачей будет удалить
все дубликаты из списка типов.

```c++
    auto parser0 = PChoice(PChar<'a'>{}, PString<'a', 'b', 'c'>{}) // returns ParseResult<variant<char, string_view>>
    auto parser1 = PChoice(PChar<'a'>{}, PChar<'b'>{}) //returns ParseResult<variant<char>>
```

# 4. Операторы
`parsecpp-advanced`
Чтобы комбинаторами `PSeq` и `PChoice` было удобнее пользоваться, давайте определим для них операторы `+` и `|`

```c++
    auto p0 = ...;
    auto p1 = ...;
    auto p2 = ...;

    auto choice = p0 | p1 | p2 //same as PChoice(p0, p1, p2)
    auto seq = p0 + p1 + p2 //same as PSeq(p0, p1, p2)
```
---
Теперь мы можем написать парсер Ipv4 адреса:
```c++
    std::expected<uint8_t, ParseError> ParseByte(std::deque<char> d) {
        assert(d.size() <= 3);
        assert(d.size() >= 1);

        if (d.size() == 1) {
            assert(c >= '0' && c <= '9');
            return c - '0';
        }

        uint16_t result = 0;

        for (char c : d) {
            assert(c >= '0' && c <= '9');
            if (result == 0 && c == '0') {
                return std::unexpected("sequence starts with 0");
            }

            result *= 10;
            result += (c - '0');
        }

        if (result > 255) {
            return std::unexpected("too large, does not fit in byte");
        }

        return uint8_t(result);
    }

    auto num = PSomeChar<'0', ..., '9'>{};
    auto byte = PApply(ParseByte, PMany(num, 1_const, 3_const));
    auto skipDot = PSkip(PChar<'.'>{})
    auto ipParser = byte + skipDot
                  + byte + skipDot
                  + byte + skipDot
                  + byte + PEof{};

    ipParser("192.168.0.1") //ok -> result = {tuple<uint8_t, uint8_t, uint8_t, uint8_t>{192, 168, 0, 1}. ""};
    ipParser("192.257.0.1") //error too large, does not fit in byte
```
---

# Что теперь?
Библиотеку можно развивать и дальше:
- Добавить лексер
- Улучшить обработку и возврат ошибок(вспомните как выглядит синтаксическая ошибка в большинстве современных компиляторов)
- Добавлять статические анализаторы
- Добавлять обертки для автоматической обработки комментариев в коде
- Сделать шаблонный pretty-printer
- ...
