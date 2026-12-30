-module(queue).

-export([empty/0, insert/2, remove/1]).

empty() ->
    {[], []}.

insert(Queue, Elem) ->
    {Front, Back} = Queue,
    {Front, [Elem | Back]}.

remove(Queue) ->
    {Front, Back} = Queue,
    case Front of
        [] -> 
            case lists:reverse(Back) of
                [] -> empty; % la cola está vacía
                [H | T] -> {ok, H, {T, []}} % mover elementos de atrás adelante
            end;
        [H | T] -> {ok, H, {T, Back}} % borrar la cabeza
    end.