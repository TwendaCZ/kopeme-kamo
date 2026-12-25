import test from 'node:test'
import assert from 'node:assert/strict'
import {Lane, GOAL, EXIT, step, winner, upgrades} from './race.js'

test('first trip, automatic bank and an affordable first pick',()=>{
  const p=new Lane(4711)
  for(let i=1;i<600&&!p.returning;i++) p.tick(step,true,i*step)
  assert.equal(p.cash,0)
  assert.equal(p.bag,4)
  assert.equal(p.goods,6)
  assert.equal(p.buy(0),false)
  for(let i=1;i<600&&p.returning;i++) p.tick(step,false,i*step)
  assert.equal(p.cash,6)
  assert.equal(p.buy(0),true)
  assert.equal(p.power,2)
  assert.equal(p.cash,2)
  assert.equal(p.buy(0),false)
})
test('new seams change position and match between lanes, five hits give a single blast',()=>{
  const a=new Lane(983), b=new Lane(983)
  for(const p of [a,b]){
    p.level[1]=2
    for(let i=0;i<5;i++){
      p.aim=p.target
      p.strike()
      assert.notEqual(p.aim,p.target)
    }
    assert.equal(p.goods,19)
    assert.equal(p.charge,5)
    p.blast()
    p.blast()
    assert.equal(p.dug,23)
    assert.equal(p.charge,0)
  }
  assert.equal(a.target,b.target)
})
test('prices stop at max and cart does not double pay',()=>{
  const p=new Lane(0)
  p.cash=10000
  upgrades.forEach(({prices},i)=>{
    for(const price of prices) {
      assert.equal(p.price(i),price)
      assert.ok(p.buy(i))
    }
    assert.ok(!p.buy(i))
  })
  const before=p.cash
  p.strike()
  for(let i=1;i<300;i++) p.tick(step,false,i*step)
  assert.equal(p.cash,before+p.power*3)
  assert.equal(p.bag,0)
})
test('automatic drill can open the exit but cannot win without running',()=>{
  const p=new Lane(1)
  p.dug=GOAL-1
  p.level[2]=1
  p.returning=true
  p.pos=p.face
  p.tick(1.2,false,1.2)
  assert.ok(p.open)
  assert.ok(!p.done && !p.returning)
  for(let i=0;i<100;i++) p.tick(step,true,2+i*step)
  assert.ok(p.done>0 && p.pos>=EXIT)
})
test('finish uses crossing time, handles ties and opposite arrival orders',()=>{
  assert.equal(winner(0,0),-1)
  assert.equal(winner(0,45),1)
  assert.equal(winner(45,0),0)
  assert.equal(winner(52.1231,52.1233),2)
  assert.equal(winner(52.006,52.004),1)
})
test('sprint is finishable without precise aiming and precision is rewarded',()=>{
  function run(precise){
    const p=new Lane(4711)
    for(let i=1;i<=180/step&&!p.done;i++){
      if(precise) p.aim=p.target
      p.blast()
      p.tick(step,true,i*step)
      for(const row of [0,3,2,1]) p.buy(row)
      assert.ok(p.cash>=0 && p.bag<=p.capacity && p.dug<=GOAL)
    }
    assert.ok(p.done)
    return p.done
  }
  assert.ok(run(true)<run(false))
})
